#include "window.h"
#include <QVideoFrame>
#include "design.h"
#include <cmath>
using namespace ui;

namespace {
constexpr int TIME = 0, ROLE = 1, TEXT = 2, FLAG = 3;
class Delegate final : public QStyledItemDelegate {
    Window *w;

public:
    explicit Delegate(Window *parent) : QStyledItemDelegate(parent), w(parent) {}
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        p->save();
        const auto r = opt.rect;
        p->setClipRect(r);
        auto s = idx.data().toString();
        const bool selected = opt.state.testFlag(QStyle::State_Selected);
        p->fillRect(r, selected ? QColor("#EBF7F4")
                                : (opt.state.testFlag(QStyle::State_MouseOver) ? QColor("#F6FAFB")
                                                                               : QColor("#FFFFFF")));
        p->setPen(QColor("#E7EDF0"));
        p->drawLine(r.bottomLeft(), r.bottomRight());
        p->setRenderHint(QPainter::Antialiasing);
        QFont f = opt.font;
        f.setPixelSize(14);
        p->setFont(f);
        if (idx.column() == TIME) {
            if (w->active == idx.row())
                p->fillRect(QRect(r.left(), r.top() + 6, 3, r.height() - 12), QColor("#0D9584"));
            f.setFamily("Consolas");
            f.setPixelSize(14);
            p->setFont(f);
            p->setPen(QColor(selected ? "#08786B" : "#4C6B82"));
            p->drawText(r, Qt::AlignCenter, s);
        } else if (idx.column() == ROLE) {
            const bool warm = (s == "女声" || s.endsWith(" 2") || s.endsWith(" 4"));
            const QRect tile(r.x() + 4, r.center().y() - 13, r.width() - 8, 27);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(warm ? "#F2EDFC" : "#E4F4F1"));
            p->drawRoundedRect(tile, 7, 7);
            f.setPixelSize(12);
            f.setWeight(QFont::DemiBold);
            p->setFont(f);
            p->setPen(QColor(warm ? "#7252AA" : "#0A786F"));
            p->drawText(tile, Qt::AlignCenter,
                        QFontMetrics(f).elidedText(s, Qt::ElideRight, tile.width() - 6));
        } else if (idx.column() == FLAG) {
            bool flag = idx.data(Qt::UserRole).toBool();
            ui::mark(flag ? "flag" : "check", flag ? "#C07A20" : "#A4B7C0", 17)
                .paint(p, QRect(r.center() - QPoint(8, 8), QSize(17, 17)));
        } else {
            p->setPen(QColor("#21374A"));
            p->drawText(r.adjusted(13, 6, -8, -6), Qt::AlignVCenter | Qt::TextWrapAnywhere, s);
        }
        p->restore();
    }
    QWidget *createEditor(QWidget *parent, const QStyleOptionViewItem &,
                          const QModelIndex &idx) const override {
        if (idx.column() == ROLE) {
            auto *c = new QComboBox(parent);
            c->setEditable(true);
            c->addItems(w->names());
            c->lineEdit()->setMaxLength(48);
            return c;
        }
        auto *e = new QPlainTextEdit(parent);
        e->setTabChangesFocus(true);
        e->setWordWrapMode(QTextOption::WrapAnywhere);
        e->setFrameShape(QFrame::NoFrame);
        return e;
    }
    void setEditorData(QWidget *ed, const QModelIndex &idx) const override {
        auto s = idx.data().toString();
        if (auto *c = qobject_cast<QComboBox *>(ed)) {
            c->setCurrentText(s);
            c->lineEdit()->selectAll();
        } else
            qobject_cast<QPlainTextEdit *>(ed)->setPlainText(s);
    }
    void setModelData(QWidget *ed, QAbstractItemModel *model, const QModelIndex &idx) const override {
        auto *c = qobject_cast<QComboBox *>(ed);
        auto t = c ? c->currentText() : qobject_cast<QPlainTextEdit *>(ed)->toPlainText();
        t = t.replace('\n', ' ').trimmed();
        if (!t.isEmpty())
            model->setData(idx, t);
    }
    bool eventFilter(QObject *o, QEvent *e) override {
        if (e->type() == QEvent::KeyPress) {
            int k = static_cast<QKeyEvent *>(e)->key();
            if ((k == Qt::Key_Return || k == Qt::Key_Enter) && qobject_cast<QPlainTextEdit *>(o)) {
                auto *ed = qobject_cast<QWidget *>(o);
                emit commitData(ed);
                emit closeEditor(ed);
                return true;
            }
        }
        return QStyledItemDelegate::eventFilter(o, e);
    }
};
} // namespace

Window::Window() {
    setWindowTitle("听记  ·  本地音视频转写");
    setAcceptDrops(true);
    const QSize available = QGuiApplication::primaryScreen()->availableGeometry().size();
    setMinimumSize(940, 620);
    resize(qBound(960, available.width() - 52, 1280), qBound(640, available.height() - 76, 824));
    auto *central = new QWidget;
    setCentralWidget(central);
    auto *outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    outer->addWidget(topBar());
    auto *split = new QSplitter;
    split->setHandleWidth(16);
    split->setChildrenCollapsible(false);
    auto *left = leftPane();
    auto *scroller = new QScrollArea;
    scroller->setFrameShape(QFrame::NoFrame);
    scroller->setWidgetResizable(true);
    scroller->setStyleSheet("QScrollArea {background:transparent;border:none;} QScrollArea>QWidget>QWidget "
                            "{background:transparent;}");
    scroller->setWidget(left);
    scroller->setMinimumWidth(326);
    scroller->setMaximumWidth(570);
    split->addWidget(scroller);
    split->addWidget(rightPane());
    split->setStretchFactor(0, 0);
    split->setStretchFactor(1, 1);
    split->setSizes({365, 850});
    auto *body = line();
    body->setContentsMargins(18, 16, 18, 13);
    body->addWidget(split);
    outer->addLayout(body, 1);
    auto *bottom = line(7);
    bottom->setContentsMargins(23, 0, 23, 12);
    bottom->addWidget(icon("lock", "#748898", 14));
    bottom->addWidget(label("本地处理  ·  音视频保留在本机", "small"));
    bottom->addStretch();
    status = label("就绪", "small");
    bottom->addWidget(status);
    outer->addLayout(bottom);
    setupPlayer();
    auto key = [this](QString keys, auto f) {
        auto *k = new QShortcut(QKeySequence(keys), this);
        connect(k, &QShortcut::activated, this, f);
    };
    key("Ctrl+O", [this] {
        if (!child)
            choose();
    });
    key("Ctrl+S", [this] {
        if (saveButton->isEnabled())
            save();
    });
    key("Ctrl+Shift+S", [this] {
        if (saveButton->isEnabled())
            save(true);
    });
    key("Ctrl+E", [this] {
        if (exportButton->isEnabled())
            requestExport();
    });
    key("Ctrl+F", [this] {
        find->setFocus();
        find->selectAll();
    });
    key("Ctrl+Space", [this] { playback->click(); });
    key("Ctrl+H", [this] {
        if (menuButton->isEnabled())
            replace();
    });
    resizeTimer->setSingleShot(true);
    resizeTimer->setInterval(75);
    connect(resizeTimer, &QTimer::timeout, this, [this] { fitRows(); });
    connect(table->horizontalHeader(), &QHeaderView::sectionResized, this, [this] { resizeTimer->start(); });
    updateMode();
    rebuild();
}

QWidget *Window::topBar() {
    auto *bar = new QFrame;
    bar->setObjectName("bar");
    auto *row = new QHBoxLayout(bar);
    row->setContentsMargins(22, 13, 22, 13);
    row->setSpacing(10);
    auto *logo = new QLabel;
    logo->setPixmap(qApp->windowIcon().pixmap(36, 36));
    row->addWidget(logo);
    row->addWidget(label("听记", "title"));
    row->addSpacing(4);
    row->addWidget(label("音视频转写", "muted"));
    row->addStretch();
    open = btn(" 打开文件", "open");
    saveButton = btn(" 保存工程", "save");
    exportButton = btn(" 导出", "out", "primary", "white");
    auto *help = btn({}, "help", "flat");
    help->setToolTip("使用说明");
    help->setIconSize({20, 20});
    row->addWidget(open);
    row->addWidget(saveButton);
    row->addWidget(exportButton);
    row->addWidget(help);
    connect(open, &QPushButton::clicked, this, [this] { choose(); });
    connect(saveButton, &QPushButton::clicked, this, [this] { save(); });
    connect(exportButton, &QPushButton::clicked, this, [this] { requestExport(); });
    connect(help, &QPushButton::clicked, this, [this] { showHelp(); });
    open->setToolTip("打开音视频或听记工程  Ctrl+O");
    saveButton->setToolTip("保存  Ctrl+S    另存为  Ctrl+Shift+S");
    exportButton->setToolTip("导出文稿或字幕  Ctrl+E");
    return bar;
}

QWidget *Window::leftPane() {
    auto *w = new QWidget;
    auto *col = new QVBoxLayout(w);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(13);
    auto *main = new QFrame;
    main->setObjectName("card");
    auto *v = new QVBoxLayout(main);
    v->setContentsMargins(16, 13, 16, 12);
    v->setSpacing(9);
    auto *header = line();
    header->addWidget(icon("media"));
    file = label("媒体预览", "head");
    file->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    header->addWidget(file, 1);
    relink = btn("重新关联", {}, "flat");
    header->addWidget(relink);
    v->addLayout(header);
    preview = new QStackedWidget;
    cover = new Cover;
    video = new QVideoSink(this);
    preview->addWidget(cover);
    preview->setMinimumHeight(135);
    preview->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    v->addWidget(preview, 1);
    cover->onClick = [this] {
        if (source.isEmpty()) {
            if (!child)
                choose();
        } else
            playback->click();
    };
    seek = new QSlider(Qt::Horizontal);
    seek->setRange(0, 0);
    seek->setCursor(Qt::PointingHandCursor);
    seek->installEventFilter(this);
    v->addWidget(seek);
    auto *controls = line(4);
    auto *rewind = btn({}, "back", "flat"), *ahead = btn({}, "next", "flat");
    rewind->setToolTip("后退 5 秒");
    ahead->setToolTip("前进 5 秒");
    playback = btn({}, "play", "round", "white");
    playback->setFixedSize(34, 34);
    playback->setToolTip("播放 / 暂停   Ctrl+空格");
    clockLabel = label("00:00:00 / 00:00:00", "small");
    speed = combo({"0.5×", "0.75×", "1.0×", "1.25×", "1.5×", "2.0×"});
    speed->setCurrentIndex(2);
    speed->setStyleSheet(
        "QComboBox{padding:3px 4px;font-size:12px;min-width:55px;}QComboBox::drop-down{width:21px;}");
    controls->addWidget(rewind);
    controls->addWidget(playback);
    controls->addWidget(ahead);
    controls->addStretch();
    controls->addWidget(clockLabel);
    controls->addStretch();
    controls->addWidget(speed);
    v->addLayout(controls);
    connect(rewind, &QPushButton::clicked, this, [this] {
        stopAt = -1;
        player->setPosition(qMax<qint64>(0, player->position() - 5000));
    });
    connect(ahead, &QPushButton::clicked, this, [this] {
        stopAt = -1;
        player->setPosition(qMin(player->duration(), player->position() + 5000));
    });
    connect(relink, &QPushButton::clicked, this, [this] {
        auto path = QFileDialog::getOpenFileName(this, "重新关联原音视频", QFileInfo(source).absolutePath(),
                                                 "音视频 (*.mp4 *.mov *.mkv *.avi *.wmv *.webm *.wav *.mp3 "
                                                 "*.m4a *.ogg *.flac *.aac *.wma *.opus);;全部文件 (*)");
        if (!path.isEmpty()) {
            setMedia(path);
            dirty();
            updateControls();
        }
    });
    col->addWidget(main, 1);
    auto *config = new QFrame;
    config->setObjectName("card");
    auto *form = new QVBoxLayout(config);
    form->setContentsMargins(16, 13, 16, 16);
    form->setSpacing(10);
    auto *head = line();
    head->addWidget(icon("tune"));
    head->addWidget(label("转写设置", "head"));
    head->addStretch();
    dictionary = btn(" 术语表", "book", "flat", "#0A8275");
    head->addWidget(dictionary);
    form->addLayout(head);
    mode = combo({"快速  ·  仅转文字", "标准  ·  区分说话人", "高精度  ·  双模型复听"});
    mode->setCurrentIndex(1);
    speakers = combo({"一男一女", "两人  ·  按编号区分", "三人", "四人", "自动估计人数", "单人  ·  不区分"});
    language = combo({"普通话", "自动识别", "英语", "日语", "韩语", "粤语"});
    auto field = [&](QString text, QComboBox *c) {
        auto *h = line(5);
        auto *l = label(text);
        l->setFixedWidth(63);
        h->addWidget(l);
        h->addWidget(c, 1);
        form->addLayout(h);
    };
    field("模式", mode);
    field("说话人", speakers);
    field("语言", language);
    green = new QCheckBox("参考双人视频的发言绿框");
    form->addWidget(green);
    green->setToolTip("仅在左右两人的绿框与声纹对应可靠时用于标记冲突，额外耗时。");
    modeHint = label({}, "hint");
    modeHint->setWordWrap(true);
    modeHint->setMinimumHeight(46);
    form->addWidget(modeHint);
    progress = new QProgressBar;
    progress->setTextVisible(false);
    progress->setFixedHeight(6);
    progress->hide();
    form->addWidget(progress);
    percentage = label({}, "teal");
    percentage->setWordWrap(true);
    percentage->hide();
    form->addWidget(percentage);
    run = btn(" 开始转写", "go", "primary", "white");
    run->setMinimumHeight(25);
    run->setIconSize({20, 20});
    halt = btn(" 取消任务", "stop", "danger", "#BA4645");
    halt->hide();
    form->addWidget(run);
    form->addWidget(halt);
    col->addWidget(config);
    connect(dictionary, &QPushButton::clicked, this, [this] { editTerms(); });
    connect(run, &QPushButton::clicked, this, [this] { start(); });
    connect(halt, &QPushButton::clicked, this, [this] { cancel(); });
    for (auto *c : {mode, speakers, language})
        connect(c, &QComboBox::currentIndexChanged, this, [this] {
            updateMode();
            if (!loading && !cues.isEmpty())
                dirty();
        });
    connect(green, &QCheckBox::toggled, this, [this] {
        if (!loading && !cues.isEmpty())
            dirty();
    });
    return w;
}

QWidget *Window::rightPane() {
    auto *w = new QFrame;
    w->setObjectName("card");
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    auto *top = line(9);
    top->addWidget(label("转写稿", "head"));
    badge = label("0 条", "badge");
    top->addWidget(badge);
    top->addStretch();
    find = new QLineEdit;
    find->addAction(mark("search", "#687D8C"), QLineEdit::LeadingPosition);
    find->setPlaceholderText("搜索文字或说话人");
    find->setClearButtonEnabled(true);
    find->setMinimumWidth(140);
    find->setMaximumWidth(225);
    top->addWidget(find, 1);
    reviewOnly = btn(" 待复核", "flag", "filter", "#AC7331");
    reviewOnly->setCheckable(true);
    top->addWidget(reviewOnly);
    menuButton = btn(" 编辑", "edit", "filter");
    top->addWidget(menuButton);
    v->addWidget(space(top, 18, 15));
    v->addWidget(rule());
    pages = new QStackedWidget;
    v->addWidget(pages, 1);
    auto *empty = new QWidget;
    auto *zero = new QVBoxLayout(empty);
    zero->setSpacing(14);
    zero->addStretch(4);
    auto *emblem = new QLabel;
    emblem->setFixedSize(80, 80);
    emblem->setAlignment(Qt::AlignCenter);
    emblem->setStyleSheet("background:#E5F5F0;border-radius:25px;");
    emblem->setPixmap(mark("text", "#128A7C", 39).pixmap(39, 39));
    zero->addWidget(emblem, 0, Qt::AlignHCenter);
    emptyTitle = label("从一段录音开始", "hero");
    zero->addWidget(emptyTitle, 0, Qt::AlignHCenter);
    emptyBody = label("导入会议视频或录音，转写稿会显示在这里。");
    emptyBody->setAlignment(Qt::AlignCenter);
    zero->addWidget(emptyBody, 0, Qt::AlignHCenter);
    zero->addSpacing(5);
    importBtn = btn(" 导入音视频", "plus", "primary", "white");
    importBtn->setMinimumWidth(145);
    importBtn->setMinimumHeight(25);
    zero->addWidget(importBtn, 0, Qt::AlignHCenter);
    zero->addStretch(5);
    pages->addWidget(empty);
    table = new QTableWidget;
    table->setColumnCount(4);
    table->setHorizontalHeaderLabels({"起始时间", "说话人", "发言内容", "复核"});
    table->verticalHeader()->hide();
    table->setShowGrid(false);
    table->setWordWrap(true);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed);
    auto *hh = table->horizontalHeader();
    hh->setSectionResizeMode(QHeaderView::Fixed);
    hh->setSectionResizeMode(TEXT, QHeaderView::Stretch);
    hh->setMinimumSectionSize(34);
    table->setColumnWidth(TIME, 93);
    table->setColumnWidth(ROLE, 88);
    table->setColumnWidth(FLAG, 56);
    table->setItemDelegate(new Delegate(this));
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    pages->addWidget(table);
    auto *lower = new QFrame;
    lower->setObjectName("foot");
    auto *lv = new QVBoxLayout(lower);
    lv->setContentsMargins(14, 10, 14, 10);
    lv->setSpacing(6);
    auto *hl = line(5);
    detail = label("点击时间回听单句，双击说话人或文字进行修改。", "muted");
    detail->setWordWrap(true);
    hl->addWidget(detail, 1);
    swap = btn("采用备选", {}, "flat");
    accept = btn(" 通过并继续", "check", "flat", "#0A8275");
    hl->addWidget(swap);
    hl->addWidget(accept);
    lv->addLayout(hl);
    subtitle = label({}, "small");
    subtitle->setWordWrap(true);
    subtitle->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lv->addWidget(subtitle);
    auto *wrap = line();
    wrap->addWidget(lower);
    v->addWidget(space(wrap, 12, 11));
    actionMenu = new QMenu(this);
    menuButton->setMenu(actionMenu);
    auto action = [this](QString s, auto fn) {
        auto *a = actionMenu->addAction(s);
        connect(a, &QAction::triggered, this, fn);
    };
    action("批量修改说话人", [this] { rename(); });
    action("查找和替换    Ctrl+H", [this] { replace(); });
    actionMenu->addSeparator();
    action("调整本句时间", [this] { editTime(); });
    action("添加一句", [this] { insertCue(); });
    action("删除本句", [this] { removeCue(); });
    actionMenu->addSeparator();
    action("工程另存为    Ctrl+Shift+S", [this] { save(true); });
    connect(importBtn, &QPushButton::clicked, this, [this] {
        if (source.isEmpty())
            choose();
        else
            start();
    });
    connect(find, &QLineEdit::textChanged, this, [this] { filter(); });
    connect(reviewOnly, &QPushButton::toggled, this, [this] { filter(); });
    connect(table, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &p) {
        if (child)
            return;
        int i = table->rowAt(p.y());
        if (i < 0)
            return;
        table->setCurrentCell(i, TEXT);
        actionMenu->popup(table->viewport()->mapToGlobal(p));
    });
    connect(table, &QTableWidget::cellClicked, this, [this](int i, int c) {
        if (c == TIME)
            play(i);
        else if (c == FLAG && !child)
            review(i);
    });
    connect(table, &QTableWidget::currentCellChanged, this, [this](int, int, int, int) {
        if (!loading)
            updateDetail();
    });
    connect(table, &QTableWidget::cellChanged, this, [this](int i, int c) {
        if (loading || i < 0 || i >= cues.size() || !table->item(i, c))
            return;
        auto &cue = cues[i];
        auto s = table->item(i, c)->text();
        if (c == ROLE)
            cue.who = s;
        else if (c == TEXT)
            cue.text = s;
        else
            return;
        dirty();
        resizeTimer->start();
        updateDetail();
        QTimer::singleShot(0, this, [this] { filter(); });
    });
    connect(swap, &QPushButton::clicked, this, [this] {
        int i = table->currentRow();
        if (i < 0 || i >= cues.size() || cues[i].alt.isEmpty())
            return;
        std::swap(cues[i].text, cues[i].alt);
        table->item(i, TEXT)->setText(cues[i].text);
        dirty();
        updateDetail();
    });
    connect(accept, &QPushButton::clicked, this, [this] {
        int i = table->currentRow();
        if (i < 0 || i >= cues.size())
            return;
        if (cues[i].review)
            review(i);
        for (int j = 1; j <= cues.size(); ++j) {
            int k = (i + j) % int(cues.size());
            if (cues[k].review && !table->isRowHidden(k)) {
                table->setCurrentCell(k, TEXT);
                play(k);
                return;
            }
        }
    });
    return w;
}

void Window::setupPlayer() {
    player->setAudioOutput(audio);
    player->setVideoSink(video);
    audio->setVolume(.85f);
    connect(video, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &frame) {
        if (frame.isValid() && player->hasVideo()) {
            auto image = frame.toImage();
            if (!image.isNull()) {
                if (image.width() > 1120)
                    image = image.scaledToWidth(1120, Qt::FastTransformation);
                cover->frame = std::move(image);
                cover->update();
            }
        }
    });
    connect(playback, &QPushButton::clicked, this, [this] {
        stopAt = -1;
        if (player->playbackState() == QMediaPlayer::PlayingState)
            player->pause();
        else
            player->play();
    });
    connect(player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        playback->setIcon(mark(s == QMediaPlayer::PlayingState ? "pause" : "play", "white"));
    });
    connect(player, &QMediaPlayer::durationChanged, this, [this](qint64 ms) {
        seek->setRange(0, int(ms));
        sync(player->position());
    });
    connect(player, &QMediaPlayer::positionChanged, this, [this](qint64 t) { sync(t); });
    connect(player, &QMediaPlayer::hasVideoChanged, this, [this](bool yes) {
        hasVideo = yes;
        refreshVideo();
    });
    connect(player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
        if (s == QMediaPlayer::LoadedMedia) {
            if (pendingRow >= 0) {
                int i = pendingRow;
                pendingRow = -1;
                play(i);
            } else if (player->hasVideo() && cover->frame.isNull() &&
                       player->playbackState() == QMediaPlayer::StoppedState)
                player->setPosition(1);
        }
    });
    connect(player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error e, const QString &) {
        if (e != QMediaPlayer::NoError && !source.isEmpty() && !child)
            status->setText("无法预览，请检查原文件或重新关联");
    });
    connect(seek, &QSlider::sliderMoved, this, [this](int t) {
        stopAt = -1;
        player->setPosition(t);
    });
    connect(speed, &QComboBox::currentIndexChanged, this, [this](int i) {
        const double rates[] = {.5, .75, 1., 1.25, 1.5, 2.};
        if (i >= 0 && i < 6)
            player->setPlaybackRate(rates[i]);
    });
}
bool Window::eventFilter(QObject *o, QEvent *e) {
    if (o == seek && e->type() == QEvent::MouseButtonPress) {
        auto *ev = static_cast<QMouseEvent *>(e);
        stopAt = -1;
        int pos = QStyle::sliderValueFromPosition(0, seek->maximum(), int(ev->position().x()) - 6,
                                                  seek->width() - 12);
        seek->setValue(pos);
        player->setPosition(pos);
        seek->setSliderDown(true);
        return true;
    }
    if (o == seek && e->type() == QEvent::MouseMove && seek->isSliderDown()) {
        auto *ev = static_cast<QMouseEvent *>(e);
        int pos = QStyle::sliderValueFromPosition(0, seek->maximum(), int(ev->position().x()) - 6,
                                                  seek->width() - 12);
        seek->setValue(pos);
        player->setPosition(pos);
        return true;
    }
    if (o == seek && e->type() == QEvent::MouseButtonRelease) {
        seek->setSliderDown(false);
        return true;
    }
    return QMainWindow::eventFilter(o, e);
}
void Window::setMedia(QString path) {
    player->stop();
    active = -1;
    pendingRow = -1;
    stopAt = -1;
    source = path;
    hasVideo = false;
    cover->frame = QImage();
    file->setText(QFileInfo(source).fileName());
    file->setToolTip(QDir::toNativeSeparators(source));
    const bool ok = QFileInfo(source).isFile();
    player->setSource(ok ? QUrl::fromLocalFile(path) : QUrl());
    playback->setEnabled(ok);
    seek->setEnabled(ok);
    refreshVideo();
    status->setText(ok ? "已载入原文件" : "找不到原音视频，可重新关联");
}
void Window::refreshVideo() {
    cover->caption = source.isEmpty()
                         ? QString()
                         : (QFileInfo(source).isFile() ? (hasVideo ? "点击播放原视频" : "点击播放原音")
                                                       : "原文件已移动，请重新关联");
    cover->update();
}
void Window::play(int i) {
    if (i < 0 || i >= cues.size() || !QFileInfo(source).isFile())
        return;
    if (player->mediaStatus() == QMediaPlayer::LoadingMedia) {
        pendingRow = i;
        return;
    }
    stopAt = -1;
    player->setPosition(cues[i].a);
    stopAt = cues[i].b;
    player->play();
}
void Window::sync(qint64 pos) {
    if (stopAt >= 0 && pos >= stopAt) {
        stopAt = -1;
        player->pause();
    }
    if (!seek->isSliderDown())
        seek->setValue(int(pos));
    clockLabel->setText(stamp(pos) + " / " + stamp(player->duration()));
    auto it =
        std::upper_bound(cues.cbegin(), cues.cend(), pos, [](qint64 t, const Cue &r) { return t < r.a; });
    int i = int(it - cues.cbegin()) - 1;
    if (i >= 0 && pos >= cues[i].b)
        i = -1;
    if (i == active || loading)
        return;
    active = i;
    table->viewport()->update();
    if (i < 0 || table->isRowHidden(i) || !table->item(i, TEXT) ||
        table->isAncestorOf(QApplication::focusWidget()))
        return;
    if (player->playbackState() == QMediaPlayer::PlayingState && stopAt < 0) {
        table->setCurrentCell(i, TEXT);
        table->scrollToItem(table->item(i, TEXT), QAbstractItemView::EnsureVisible);
    }
}

QStringList Window::names() const {
    QStringList options;
    for (const auto &cue : cues)
        if (!options.contains(cue.who))
            options << cue.who;
    for (auto s : {"男声", "女声", "发言人", "背景声"})
        if (!options.contains(s))
            options << s;
    return options;
}
void Window::rebuild(int row) {
    loading = true;
    table->setUpdatesEnabled(false);
    table->clearContents();
    table->setRowCount(int(cues.size()));
    for (int i = 0; i < cues.size(); ++i) {
        const auto &r = cues[i];
        QStringList cells{stamp(r.a), r.who, r.text, {}};
        for (int j = 0; j < 4; ++j) {
            auto *item = new QTableWidgetItem(cells[j]);
            if (j == FLAG || j == TIME)
                item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            if (j == FLAG) {
                item->setData(Qt::UserRole, r.review);
                item->setToolTip(r.review ? "点击标为已确认" : "点击标为待复核");
            }
            if (j == TIME)
                item->setToolTip("回听  " + stamp(r.a) + " – " + stamp(r.b));
            if (j == ROLE)
                item->setToolTip(r.who + " · 双击修改");
            table->setItem(i, j, item);
        }
    }
    table->setUpdatesEnabled(true);
    loading = false;
    if (row >= 0 && row < cues.size())
        table->setCurrentCell(row, TEXT);
    else
        table->setCurrentCell(-1, -1);
    pages->setCurrentIndex(cues.isEmpty() ? 0 : 1);
    filter();
    resizeTimer->start();
    updateControls();
    updateDetail();
}
void Window::fitRows() {
    QFont f = table->font();
    f.setPixelSize(14);
    QFontMetrics fm(f);
    int width = qMax(60, table->columnWidth(TEXT) - 24);
    table->setUpdatesEnabled(false);
    for (int i = 0; i < cues.size(); ++i) {
        if (table->isRowHidden(i))
            continue;
        auto box = fm.boundingRect(QRect(0, 0, width, 10000), Qt::TextWrapAnywhere, cues[i].text);
        table->setRowHeight(i, qMax(54, box.height() + 25));
    }
    table->setUpdatesEnabled(true);
}
void Window::filter() {
    if (loading)
        return;
    const QString key = find->text().trimmed();
    int first = -1;
    for (int i = 0; i < cues.size(); ++i) {
        const auto &r = cues[i];
        bool show = (!reviewOnly->isChecked() || r.review) &&
                    (key.isEmpty() || r.text.contains(key, Qt::CaseInsensitive) ||
                     r.who.contains(key, Qt::CaseInsensitive));
        table->setRowHidden(i, !show);
        if (show && first < 0)
            first = i;
    }
    int now = table->currentRow();
    if ((now >= 0 && table->isRowHidden(now)) || (now < 0 && (!key.isEmpty() || reviewOnly->isChecked())))
        table->setCurrentCell(first, first < 0 ? -1 : TEXT);
    count();
    updateDetail();
    resizeTimer->start();
}
void Window::count() {
    int marked = 0, total = 0;
    for (int i = 0; i < cues.size(); ++i) {
        if (cues[i].review)
            ++marked;
        if (!table->isRowHidden(i))
            ++total;
    }
    badge->setText(total == cues.size() ? QString("%1 条").arg(total)
                                        : QString("%1 / %2 条").arg(total).arg(cues.size()));
    reviewOnly->setText(QString(" 待复核 %1").arg(marked));
}
void Window::review(int i) {
    if (i < 0 || i >= cues.size())
        return;
    auto &cue = cues[i];
    cue.review = !cue.review;
    auto *item = table->item(i, FLAG);
    item->setData(Qt::UserRole, cue.review);
    item->setToolTip(cue.review ? "点击标为已确认" : "点击标为待复核");
    dirty();
    filter();
}
void Window::updateDetail() {
    int i = table->currentRow();
    bool valid = i >= 0 && i < cues.size() && !table->isRowHidden(i);
    bool alt = valid && !cues[i].alt.isEmpty();
    swap->setVisible(alt && !child);
    accept->setVisible(valid && cues[i].review && !child);
    subtitle->setVisible(alt);
    if (!valid) {
        detail->setText(!cues.isEmpty() && (!find->text().isEmpty() || reviewOnly->isChecked())
                            ? "没有选中的匹配项，可更换关键词或清除筛选。"
                            : "点击时间回听单句，双击说话人或文字进行修改。");
        return;
    }
    auto &cue = cues[i];
    detail->setText(stamp(cue.a) + " – " + stamp(cue.b) + "    " +
                    (cue.review ? (cue.reason.isEmpty() ? "待复核" : cue.reason) : "已确认"));
    subtitle->setText("备选    " + cue.alt.left(300));
}

void Window::editTerms() {
    QDialog dlg(this);
    dlg.setWindowTitle("术语表");
    dlg.resize(500, 395);
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 18, 20, 18);
    v->setSpacing(12);
    v->addWidget(label("识别提示与自动替换", "head"));
    auto *help = label("每行一个术语。高精度模式会参考前 420 "
                       "个字符。\n用等号指定自动替换规则，所有模式都适用，区分大小写。");
    v->addWidget(help);
    auto *editor = new QPlainTextEdit(terms);
    editor->setPlaceholderText("例如\nPostWindowArea\nG5Post\n回掉=回调");
    v->addWidget(editor);
    auto *h = line();
    h->addWidget(label("保存在当前工程，下次转写生效。", "small"));
    h->addStretch();
    auto *ok = btn("保存术语", {}, "primary");
    h->addWidget(ok);
    v->addLayout(h);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (dlg.exec()) {
        terms = editor->toPlainText().trimmed();
        if (!cues.isEmpty())
            dirty();
        updateMode();
    }
}
void Window::rename() {
    QDialog dlg(this);
    dlg.setWindowTitle("批量修改说话人");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(20, 20, 20, 20);
    v->setSpacing(12);
    v->addWidget(label("修改整篇转写稿的标签，也可以交换两人名称。"));
    QMap<QString, QLineEdit *> fields;
    for (const auto &r : cues)
        if (!fields.contains(r.who)) {
            auto *h = line();
            auto *title = label(r.who);
            title->setMinimumWidth(90);
            h->addWidget(title);
            auto *edit = new QLineEdit(r.who);
            edit->setMaxLength(48);
            fields[r.who] = edit;
            h->addWidget(edit);
            v->addLayout(h);
        }
    auto *ok = btn("应用到全部发言", {}, "primary");
    v->addWidget(ok);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (!dlg.exec())
        return;
    for (auto &r : cues) {
        auto name = fields[r.who]->text().trimmed();
        if (!name.isEmpty())
            r.who = name;
    }
    dirty();
    rebuild(table->currentRow());
}
void Window::replace() {
    QDialog dlg(this);
    dlg.setWindowTitle("查找和替换");
    dlg.setMinimumWidth(420);
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(24, 20, 24, 20);
    v->setSpacing(11);
    auto *a = new QLineEdit(find->text()), *b = new QLineEdit;
    a->setPlaceholderText("查找原文");
    b->setPlaceholderText("替换为");
    v->addWidget(a);
    v->addWidget(b);
    auto *hint = label("在全文中查找，区分大小写。");
    v->addWidget(hint);
    auto *ok = btn("全部替换", {}, "primary");
    v->addWidget(ok);
    auto countMatches = [this, a, b, hint, ok] {
        auto s = a->text();
        int n = 0;
        if (!s.isEmpty())
            for (const auto &r : cues)
                if (r.text.contains(s))
                    ++n;
        hint->setText(QString("全文匹配 %1 条发言，区分大小写。").arg(n));
        ok->setEnabled(n > 0 && !b->text().trimmed().isEmpty());
    };
    countMatches();
    for (auto *e : {a, b})
        connect(e, &QLineEdit::textChanged, &dlg, countMatches);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (!dlg.exec())
        return;
    for (auto &r : cues)
        r.text.replace(a->text(), b->text());
    find->clear();
    dirty();
    rebuild(table->currentRow());
}
void Window::editTime() {
    int i = table->currentRow();
    if (i < 0) {
        fail("请先选中需要调整的那一行。");
        return;
    }
    auto &r = cues[i];
    QDialog dlg(this);
    dlg.setWindowTitle("调整时间");
    auto *form = new QFormLayout(&dlg);
    form->setContentsMargins(20, 20, 20, 20);
    form->setSpacing(12);
    auto field = [&](QString title, qint64 ms) {
        auto *v = new QDoubleSpinBox;
        v->setDecimals(3);
        v->setRange(0, 999999);
        v->setValue(ms / 1000.);
        v->setSingleStep(.1);
        v->setSuffix(" 秒");
        form->addRow(title, v);
        return v;
    };
    auto *a = field("开始", r.a), *b = field("结束", r.b);
    auto *ok = btn("保存时间", {}, "primary");
    form->addRow(ok);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (dlg.exec()) {
        auto x = qRound64(1000 * a->value()), y = qRound64(1000 * b->value());
        if (y <= x || (i > 0 && x < cues[i - 1].b) || (i + 1 < cues.size() && y > cues[i + 1].a) ||
            (player->duration() > 0 && y > player->duration() + 100))
            return fail("结束时间应晚于开始时间，且时间不能与前后发言重叠或超出原片。");
        r.a = x;
        r.b = y;
        dirty();
        rebuild(i);
    }
}
void Window::insertCue() {
    int i = table->currentRow();
    if (i < 0) {
        fail("请先选中一句，在该句之后添加。");
        return;
    }
    auto r = cues.at(i);
    qint64 bound = i + 1 < cues.size() ? cues[i + 1].a : player->duration();
    auto a = r.b;
    auto b = qMin<qint64>(bound, a + 2000);
    if (b - a < 250) {
        if (r.b - r.a < 500)
            return fail("可用时间过短，请先调整本句时间。");
        a = (r.a + r.b) / 2;
        b = r.b;
    }
    bool ok = false;
    auto text =
        QInputDialog::getText(this, "添加一句",
                              QString("%1 – %2   %3\n%4")
                                  .arg(stamp(a), stamp(b), r.who,
                                       a < r.b ? "没有足够间隔，将使用原句后半段时间。" : "请输入新增文字。"),
                              QLineEdit::Normal, {}, &ok)
            .trimmed();
    if (!ok || text.isEmpty())
        return;
    cues[i].b = a;
    cues.insert(i + 1, Cue{a, b, r.who, text, {}, {}, {}, false});
    loading = true;
    find->clear();
    reviewOnly->setChecked(false);
    dirty();
    rebuild(i + 1);
}
void Window::removeCue() {
    int i = table->currentRow();
    if (i < 0)
        return fail("请先选中需要删除的那一行。");
    if (cues.size() == 1)
        return fail("请保留至少一条发言。");
    if (QMessageBox::question(this, "删除这句发言", "确定删除选中的这一句？",
                              QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    cues.removeAt(i);
    dirty();
    rebuild(qMin(i, int(cues.size() - 1)));
}
void Window::showHelp() {
    QDialog dlg(this);
    dlg.resize(570, 505);
    dlg.setWindowTitle("使用说明");
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(21, 20, 21, 20);
    v->setSpacing(14);
    v->addWidget(label("听记    1.0    /    本地音视频转写", "head"));
    auto *help = new QPlainTextEdit;
    help->setReadOnly(true);
    QFile f(appDir() + "/使用说明.txt");
    if (f.open(QIODevice::ReadOnly))
        help->setPlainText(QString::fromUtf8(f.readAll()));
    else
        help->setPlainText(
            "打开本地音视频，选择识别模式后点击开始转写。点击时间回听，双击校对文字，保存工程或导出。");
    v->addWidget(help);
    auto *done = btn("知道了", {}, "primary");
    v->addWidget(done, 0, Qt::AlignRight);
    connect(done, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}
