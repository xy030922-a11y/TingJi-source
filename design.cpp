#include "design.h"
#include <QSvgRenderer>
#include <cmath>
#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace ui {
namespace {
bool nightMode = false;
struct Swatch {
    const char *role;
    const char *day;
    const char *night;
};
constexpr Swatch colors[] = {{"canvas", "#F3F5FA", "#10121B"},     {"surface", "#FFFFFF", "#1A1E2B"},
                             {"alt", "#F5F6FB", "#24293A"},        {"soft", "#FAFAFE", "#1F2332"},
                             {"edge", "#E3E6EE", "#2E3446"},       {"line", "#EDF0F5", "#2A2F40"},
                             {"bound", "#DDE1EB", "#383F54"},      {"heading", "#171C34", "#F3F4FC"},
                             {"ink", "#383F59", "#DEE3F6"},        {"body", "#282F47", "#E0E4F4"},
                             {"dim", "#616B84", "#AFB8D2"},        {"quiet", "#747F97", "#99A4C0"},
                             {"faint", "#939EB6", "#848EAA"},      {"disabled", "#9DA6BA", "#7985A1"},
                             {"accent", "#5742D6", "#AE9DFF"},     {"accentWash", "#F0EDFF", "#332D56"},
                             {"accentPale", "#F7F6FF", "#282442"}, {"accentLine", "#C5BCFE", "#6555AE"},
                             {"hover", "#F7F8FD", "#232838"},      {"track", "#E3E5F0", "#3B4159"},
                             {"amber", "#B26915", "#FFC273"},      {"honey", "#FFF6E5", "#432F1A"},
                             {"green", "#178062", "#67DCB9"},      {"greenWash", "#EAF8F3", "#1B3734"},
                             {"red", "#BC4E4E", "#FF998F"},        {"rose", "#FFF1EF", "#402932"},
                             {"bgDisabled", "#F0F2F7", "#272C3D"}, {"wave", "#BCC2D7", "#515B7A"},
                             {"paleText", "#FFFFFF", "#D1D6E8"}};
QString pathFor(const QString &id) {
    static const QMap<QString, QString> paths{
        {"open", "M3 18V6Q3 4 5 4H10L12 7H19Q21 7 21 9V10M3 19L6 11H22L19 20H4Q3 20 3 18Z"},
        {"save", "M4 3H16L20 7V21H4Z M8 3V9H15V3 M8 21V14H16V21"},
        {"out", "M12 3V15M7 10L12 15L17 10M4 15V20H20V15"},
        {"plus", "M5 12H19M12 5V19"},
        {"media", "M3 5H21V19H3Z M10 9L15 12L10 15Z"},
        {"tune", "M3 7H8 M12 7H21 M3 17H14 M18 17H21 M8 5H12V9H8Z M14 15H18V19H14Z"},
        {"text", "M6 3H15L19 7V21H5V3Z M9 9H13M9 13H15 M9 17H13"},
        {"search", "M17 17L21 21M18 10.5A7.5 7.5 0 1 1 3 10.5A7.5 7.5 0 1 1 18 10.5"},
        {"play", "M7 4L20 12L7 20Z"},
        {"pause", "M7 5H10V19H7Z M14 5H17V19H14Z"},
        {"go", "M4 9V15 M8 5V19 M12 2V22 M16 6V18 M20 9V15"},
        {"stop", "M6 6H18V18H6Z"},
        {"flag", "M5 21V4C11 1 13 7 20 4V14C13 17 11 11 5 14"},
        {"check", "M4 12L10 18L20 6"},
        {"arrow", "M7 10L12 15L17 10"},
        {"back", "M8 3L4 6L8 9M5 6A9 9 0 1 1 3 14 M14 9H10V12H12A2.5 2.5 0 1 1 10 16"},
        {"next", "M16 3L20 6L16 9M19 6A9 9 0 1 0 21 14 M14 9H10V12H12A2.5 2.5 0 1 1 10 16"},
        {"help", "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12 M9 9A3 3 0 1 1 13 12Q12 12 12 14M12 17V17.1"},
        {"lock", "M6 10H18V20H6Z M8 10V7A4 4 0 0 1 16 7V10 M12 14V16"},
        {"clock", "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12 M12 7V12L15 14"},
        {"book", "M12 6Q8 3 3 5V19Q8 17 12 20Q16 17 21 19V5Q16 3 12 6V20"},
        {"sun", "M12 2V4M12 20V22M2 12H4M20 12H22M5 5L6.5 6.5M17.5 17.5L19 19M19 5L17.5 6.5M6.5 17.5L5 "
                "19M16.5 12A4.5 4.5 0 1 1 7.5 12A4.5 4.5 0 1 1 16.5 12"},
        {"moon", "M21 14.3A9.3 9.3 0 0 1 9.7 3A9.25 9.25 0 1 0 21 14.3Z"},
        {"bolt", "M14 2L4 14H11L10 22L20 10H13Z"},
        {"layers", "M12 3L22 8L12 13L2 8Z M3 12L12 16.5L21 12M3 16L12 20.5L21 16"},
        {"stars", "M10 3Q10 11 2 12Q10 13 10 21Q11 13 18 12Q11 11 10 3M19 2V8M16 5H22"},
        {"upload", "M12 16V3M7 8L12 3L17 8M4 15V20H20V15"},
        {"safe", "M12 2L20 5V11Q20 18 12 22Q4 18 4 11V5Z M8 12L11 15L16 9"},
        {"people", "M8 4A3 3 0 1 0 8 10A3 3 0 1 0 8 4M2 20V18Q2 14 8 14Q14 14 14 18V20 M15 4Q21 7 15 10 M17 "
                   "14Q22 15 22 19"},
        {"globe", "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12M3 12H21 M12 3C7 8 7 16 12 21C17 16 17 8 12 3"},
        {"headset", "M3 15V12A9 9 0 0 1 21 12V15M3 14H7V20H5Q3 20 3 18Z M21 14H17V20H19Q21 20 21 18Z"},
        {"link", "M10 14L14 10M12 7L15 4A4 4 0 0 1 21 10L17 14M12 17L9 20A4 4 0 0 1 3 14L7 10"},
        {"edit", "M5 16L17 4L20 7L8 19L4 20Z M14 7L17 10"}};
    return paths.value(id);
}

// Draw glyphs at the target pixel ratio so native controls remain sharp at 125% and 150%.
QPixmap glyph(const QString &id, const QString &ink, int size) {
    const QString key = "tingji/" + id + "/" + ink + "/" + QString::number(size);
    QPixmap pix;
    if (QPixmapCache::find(key, &pix))
        return pix;
    const bool solid = id == "play" || id == "pause" || id == "stop";
    auto svg = QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='%1' stroke='%2' "
                       "fill='%3' stroke-linecap='round' stroke-linejoin='round' stroke-width='1.8'/></svg>")
                   .arg(pathFor(id), ink, solid ? ink : "none");
    QSvgRenderer renderer(svg.toUtf8());
    pix = QPixmap(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    renderer.render(&p);
    p.end();
    QPixmapCache::insert(key, pix);
    return pix;
}
class GlyphEngine final : public QIconEngine {
    QString id, ink;
    int extent;

public:
    GlyphEngine(QString id_, QString ink_, int extent_)
        : id(std::move(id_)), ink(std::move(ink_)), extent(extent_) {}
    QIconEngine *clone() const override { return new GlyphEngine(id, ink, extent); }
    QPixmap pixmap(const QSize &s, QIcon::Mode m, QIcon::State) override {
        return glyph(id, tone(m == QIcon::Disabled ? (ink == "white" ? "#E6E2F9" : "disabled") : ink),
                     qMax(1, qMin(s.width(), s.height())));
    }
    QSize actualSize(const QSize &s, QIcon::Mode, QIcon::State) override {
        return QSize(extent, extent).boundedTo(s);
    }
    void paint(QPainter *p, const QRect &r, QIcon::Mode m, QIcon::State st) override {
        const int side = qMin(r.width(), r.height());
        const int n = qCeil(side * p->device()->devicePixelRatioF());
        QRect dst(0, 0, side, side);
        dst.moveCenter(r.center());
        p->drawPixmap(dst, pixmap(QSize(n, n), m, st));
    }
};
class GlyphLabel final : public QLabel {
    QIcon emblem;

public:
    GlyphLabel(const QString &id, const QString &ink, int size) : emblem(mark(id, ink, size)) {
        setFixedSize(size, size);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        emblem.paint(&p, rect());
    }
};
class Choice final : public QComboBox {
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter p(this);
        mark("arrow", isEnabled() ? "dim" : "disabled", 16)
            .paint(&p, QRect(width() - 24, height() / 2 - 8, 16, 16));
    }
    void wheelEvent(QWheelEvent *e) override {
        if (hasFocus() || view()->isVisible())
            QComboBox::wheelEvent(e);
        else
            e->ignore();
    }
};
class Switch final : public QCheckBox {
public:
    explicit Switch(const QString &s) : QCheckBox(s) {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(27);
    }
    QSize sizeHint() const override { return QSize(fontMetrics().horizontalAdvance(text()) + 56, 29); }
    bool hitButton(const QPoint &p) const override { return rect().contains(p); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(color(isEnabled() ? "ink" : "disabled"));
        p.drawText(rect().adjusted(0, 0, -44, 0), Qt::AlignLeft | Qt::AlignVCenter, text());
        auto bg = (!isEnabled() ? color("track") : isChecked() ? QColor("#7255F3") : color("wave"));
        const int y = height() / 2 - 10;
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(QRectF(width() - 37, y, 36, 20), 10, 10);
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(width() - 34 + (isChecked() ? 16 : 0), y + 3, 14, 14));
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(color("accent"));
            p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);
        }
    }
};
} // namespace
bool dark() { return nightMode; }
QString tone(const QString &role) {
    for (const auto &s : colors)
        if (role == QLatin1String(s.role))
            return QLatin1String(nightMode ? s.night : s.day);
    return role;
}
QIcon mark(QString id, QString ink, int size) { return QIcon(new GlyphEngine(id, ink, size)); }
QLabel *icon(QString id, QString ink, int size) { return new GlyphLabel(id, ink, size); }
QLabel *label(const QString &s, const QString &style) {
    auto *l = new QLabel(s);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(style);
    return l;
}
QPushButton *btn(QString text, QString id, QString style, QString ink) {
    auto *b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setObjectName(style);
    b->setAutoDefault(false);
    if (!id.isEmpty()) {
        b->setIcon(mark(id, ink));
        b->setIconSize({17, 17});
    }
    return b;
}
QComboBox *combo(QStringList labels) {
    auto *c = new Choice;
    c->addItems(labels);
    c->setCursor(Qt::PointingHandCursor);
    c->setFocusPolicy(Qt::StrongFocus);
    return c;
}
QCheckBox *toggle(const QString &s) { return new Switch(s); }
QHBoxLayout *line(int spacing) {
    auto *h = new QHBoxLayout;
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(spacing);
    return h;
}
QWidget *space(QLayout *layout, int h, int v) {
    auto *w = new QWidget;
    layout->setContentsMargins(h, v, h, v);
    w->setLayout(layout);
    return w;
}
QFrame *rule() {
    auto *f = new QFrame;
    f->setFixedHeight(1);
    f->setObjectName("rule");
    return f;
}

QColor speakerColor(const QString &name, bool background) {
    static const char *palettes[][4] = {{"#6348CE", "#F0EBFF", "#BCA9FF", "#362F59"},
                                        {"#077E76", "#DDF7F2", "#6CD7C4", "#173E40"},
                                        {"#2867B2", "#EAF2FE", "#89C4FF", "#20395A"},
                                        {"#A95134", "#FDEDE6", "#F6AB89", "#482F2C"},
                                        {"#626C84", "#EDF0F6", "#AFB9D4", "#30374B"}};
    int index = 0;
    if (name == "女声")
        index = 0;
    else if (name == "男声")
        index = 1;
    else if (name == "背景声" || name == "未分辨")
        index = 4;
    else if (name.startsWith("说话人 "))
        index = (name.mid(4).toInt() + 3) % 4;
    else
        for (auto ch : name)
            index = (index * 31 + ch.unicode()) % 4;
    return QColor(palettes[qBound(0, index, 4)][(nightMode ? 2 : 0) + (background ? 1 : 0)]);
}

ModeTabs::ModeTabs() {
    setAttribute(Qt::WA_StyledBackground);
    setObjectName("modes");
    auto *row = line(3);
    row->setContentsMargins(4, 4, 4, 4);
    setLayout(row);
    QStringList names{"快速", "标准", "高精度"}, icons{"bolt", "layers", "stars"};
    for (int i = 0; i < 3; ++i) {
        auto *b = btn(" " + names[i], icons[i], "tab", "dim");
        b->setCheckable(true);
        b->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        b->setFixedHeight(34);
        group.addButton(b, i);
        row->addWidget(b, 1);
        connect(b, &QAbstractButton::toggled, this,
                [=](bool yes) { b->setIcon(mark(icons[i], yes ? "accent" : "dim")); });
    }
    group.button(1)->setChecked(true);
    connect(&group, &QButtonGroup::idToggled, this, [this](int, bool yes) {
        if (yes && changed)
            changed();
    });
}
void ModeTabs::setCurrentIndex(int index) {
    if (auto *b = group.button(index))
        b->setChecked(true);
}

void applyStyle(bool night) {
    nightMode = night;
    if (qApp->style()->objectName() != "fusion")
        qApp->setStyle("Fusion");
    auto p = qApp->style()->standardPalette();
    p.setColor(QPalette::Window, color("canvas"));
    p.setColor(QPalette::WindowText, color("body"));
    p.setColor(QPalette::Text, color("body"));
    p.setColor(QPalette::Base, color("surface"));
    p.setColor(QPalette::Button, color("alt"));
    p.setColor(QPalette::ButtonText, color("ink"));
    p.setColor(QPalette::AlternateBase, color("alt"));
    p.setColor(QPalette::Highlight, QColor("#6852E7"));
    p.setColor(QPalette::Link, color("accent"));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, color("faint"));
    for (auto role : {QPalette::Text, QPalette::WindowText, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, color("disabled"));
    qApp->setPalette(p);
    QString css = R"CSS(
        * {font-family:"Microsoft YaHei UI","Microsoft YaHei","Segoe UI";font-size:14px;color:@body@;outline:0;}
        QMainWindow, QDialog {background:@canvas@;}
        QToolTip {background:#22263A;color:white;padding:6px 9px;border:0;border-radius:5px;font-size:12px;}
        #bar, #card {background:@surface@;border:1px solid @edge@;border-radius:17px;}
        #bar {border-radius:0;border-width:0 0 1px 0;}
        #rule {background:@line@;border:0;}
        #title {font-size:22px;font-weight:700;letter-spacing:1px;color:@heading@;}
        #head {font-size:16px;font-weight:700;color:@heading@;}
        #hero {font-size:25px;font-weight:700;color:@heading@;}
        #muted {font-size:13px;color:@dim@;}
        #small {font-size:12px;color:@quiet@;}
        #field {font-size:13px;color:@ink@;font-weight:500;}
        #time {font-family:Consolas;font-size:13px;color:@dim@;}
        #teal {color:@accent@;font-size:13px;font-weight:600;}
        #badge {background:@accentWash@;color:@accent@;border-radius:10px;padding:3px 9px;font-size:12px;font-weight:600;}
        #pill {background:@greenWash@;color:@green@;border-radius:12px;padding:5px 10px;font-size:12px;}
        #hint {color:@dim@;font-size:12px;}
        #foot {background:@alt@;border:1px solid @line@;border-radius:11px;}
        #modes {background:@alt@;border:1px solid @line@;border-radius:12px;}
        #key {font-family:"Segoe UI";font-size:12px;color:@dim@;background:@soft@;border:1px solid @bound@;border-bottom-width:2px;border-radius:5px;padding:2px 7px;}
        QPushButton {border:1px solid @bound@;background:@surface@;padding:7px 14px;border-radius:9px;font-weight:500;min-height:20px;font-size:13px;color:@ink@;}
        QPushButton:hover,QPushButton:focus {background:@accentPale@;border-color:@accentLine@;color:@accent@;}
        QPushButton:pressed {background:@accentWash@;}
        QPushButton:disabled {color:@disabled@;background:@soft@;border-color:@edge@;}
        QPushButton#primary, QPushButton#round {background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #7052F0,stop:1 #524BE9);color:white;border:none;font-weight:600;}
        QPushButton#primary:hover, QPushButton#round:hover, QPushButton#primary:focus {background:#5541D7;}
        QPushButton#primary:pressed, QPushButton#round:pressed {background:#4534B6;}
        QPushButton#primary:disabled,QPushButton#round:disabled {background:@wave@;color:@paleText@;}
        QPushButton#round {border-radius:19px;padding:0;min-width:38px;max-width:38px;min-height:38px;max-height:38px;}
        QPushButton#tab {background:transparent;color:@dim@;border:1px solid transparent;border-radius:8px;padding:0;font-weight:500;min-height:32px;}
        QPushButton#tab:hover {background:@hover@;color:@accent@;}
        QPushButton#tab:checked {background:@surface@;color:@accent@;border-color:@edge@;font-weight:600;}
        QPushButton#tab:focus {border-color:@accentLine@;}
        QPushButton#tab:disabled {color:@disabled@;}
        QPushButton#danger {color:@red@;background:@rose@;border:none;}
        QPushButton#flat,QPushButton#tool,QPushButton#link {background:transparent;border:1px solid transparent;padding:5px 7px;color:@dim@;font-size:13px;}
        QPushButton#tool {padding:0;border-radius:9px;min-height:30px;}
        QPushButton#link {color:@accent@;font-weight:600;}
        QPushButton#flat:hover,QPushButton#tool:hover,QPushButton#link:hover {background:@accentWash@;color:@accent@;}
        QPushButton#flat:focus,QPushButton#tool:focus,QPushButton#link:focus {border-color:@accentLine@;}
        QPushButton#flat:disabled,QPushButton#link:disabled {color:@disabled@;}
        QPushButton#filter {font-size:13px;padding:7px 11px;}
        QPushButton#filter:checked {border-color:@amber@;background:@honey@;color:@amber@;}
        QPushButton#confirm {background:@accentWash@;border:0;color:@accent@;padding:6px 10px;font-weight:600;font-size:13px;}
        QPushButton#confirm:hover {background:@surface@;}
        QPushButton::menu-indicator {width:0;height:0;}
        QLineEdit, QComboBox, QPlainTextEdit, QDoubleSpinBox {
            background:@surface@;border:1px solid @bound@;border-radius:9px;padding:7px 11px;min-height:21px;
            selection-background-color:#6852E7;selection-color:white;}
        QLineEdit#search {border-color:@edge@;background:@soft@;padding:6px 8px;font-size:13px;}
        QLineEdit#search:focus,QLineEdit:focus,QComboBox:focus,QComboBox:hover,QPlainTextEdit:focus {border-color:@accentLine@;background:@surface@;}
        QComboBox::drop-down {border:0;width:23px;}
        QComboBox:disabled,QLineEdit:disabled {color:@disabled@;background:@bgDisabled@;}
        QComboBox#speed {background:@alt@;border:none;padding:4px 7px;font-size:12px;font-weight:600;color:@ink@;min-height:21px;}
        QComboBox#speed:disabled {color:@disabled@;}
        QComboBox QAbstractItemView,QMenu {padding:5px;background:@surface@;border:1px solid @edge@;
            color:@body@;selection-color:@accent@;selection-background-color:@accentWash@;}
        QComboBox QAbstractItemView::item {padding:6px;min-height:22px;}
        QMenu::item {padding:9px 22px 9px 16px;border-radius:5px;}
        QMenu::item:selected {background:@accentWash@;color:@accent@;}
        QMenu::separator {height:1px;margin:5px;background:@line@;}
        QTableView {border:none;background:@surface@;gridline-color:transparent;selection-background-color:@accentPale@;}
        QHeaderView {background:@alt@;}
        QHeaderView::section {background:@alt@;font-size:12px;font-weight:500;color:@dim@;padding:10px 6px;border:none;}
        QTableView QPlainTextEdit {font-size:15px;padding:5px 8px;}
        QScrollBar:vertical {width:11px;background:transparent;margin:3px 2px;}
        QScrollBar::handle:vertical {background:@track@;border-radius:3px;min-height:42px;}
        QScrollBar::handle:vertical:hover {background:@faint@;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
        QProgressBar {background:@track@;border:none;border-radius:4px;}
        QProgressBar::chunk {background:#765CF5;border-radius:4px;}
        QCheckBox {spacing:8px;font-size:13px;}
        QCheckBox:disabled {color:@disabled@;}
        QSplitter::handle {background:transparent;}
        QScrollArea {background:transparent;border:none;}
        QScrollArea>QWidget>QWidget {background:transparent;}
    )CSS";
    for (const auto &s : colors)
        css.replace("@" + QString::fromLatin1(s.role) + "@", QLatin1String(night ? s.night : s.day));
    qApp->setStyleSheet(css);
}
QIcon brand() {
    QIcon logo;
    for (int n : {16, 20, 24, 32, 40, 48, 64, 80, 96, 128, 256}) {
        QPixmap image(n, n);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(n / 100., n / 100.);
        QLinearGradient fill(8, 0, 85, 100);
        fill.setColorAt(0, QColor("#9272FF"));
        fill.setColorAt(.55, QColor("#654FF5"));
        fill.setColorAt(1, QColor("#4141DA"));
        p.setBrush(fill);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(1, 1, 98, 98), 28, 28);
        const int lengths[] = {14, 34, 56, 30, 12};
        for (int j = 0; j < 5; ++j) {
            double x = 20 + j * 15, y = 50 + (j == 1 ? 4 : j == 3 ? -4 : 0);
            p.setPen(QPen(j == 2 ? QColor("#C4FFED") : Qt::white, 8.3, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(x, y - lengths[j] / 2.), QPointF(x, y + lengths[j] / 2.));
        }
        p.end();
        logo.addPixmap(image);
    }
    return logo;
}

void DropArea::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QRectF r = QRectF(rect()).adjusted(2, 2, -2, -2);
    QLinearGradient fill(r.topLeft(), r.bottomRight());
    fill.setColorAt(0, color("soft"));
    fill.setColorAt(.52, color("surface"));
    fill.setColorAt(1, color("soft"));
    p.setBrush(drag ? QBrush(color("accentWash")) : QBrush(fill));
    QPen stroke(color(drag ? "accent" : "accentLine"), drag ? 2. : 1.3);
    stroke.setDashPattern({5., 5.});
    p.setPen(stroke);
    p.drawRoundedRect(r, 16, 16);
}

Illustration::Illustration() {
    setMinimumSize(210, 110);
    setMaximumHeight(226);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}
void Illustration::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    // Compose the import illustration in device-independent coordinates.
    const auto k = qMin(width() / 364., height() / 224.);
    p.translate(width() / 2., height() / 2.);
    p.scale(k, k);
    QRadialGradient glow(0, 0, 171);
    glow.setColorAt(0, nightMode ? QColor(94, 72, 185, 136) : QColor(199, 187, 255, 178));
    glow.setColorAt(1, QColor(141, 121, 245, 0));
    p.save();
    p.scale(1, .68);
    p.setBrush(glow);
    p.drawEllipse(QPointF(0, 0), 171, 171);
    p.restore();
    for (int j = -11; j <= 11; ++j)
        for (int i = -5; i <= 5; ++i) {
            double d = std::hypot(j / 12., i / 6.);
            if (d > 1 || d < .50)
                continue;
            QColor dot = color("accent");
            dot.setAlphaF(float(.38 * (1.0 - d) + .07));
            p.setBrush(dot);
            p.drawEllipse(QPointF(j * 14., i * 14.), 1.15, 1.15);
        }
    auto rect = [&](double x, double y, double w, double h, double radius, QBrush brush) {
        p.setBrush(brush);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(x, y, w, h), radius, radius);
    };
    auto shadow = [&](QRectF box, double rad, QColor c) {
        for (int i = 1; i <= 14; ++i) {
            c.setAlpha(15 - i);
            p.setPen(Qt::NoPen);
            p.setBrush(c);
            p.drawRoundedRect(box.adjusted(-i * .93, 6 - i * .7, i * .93, 6 + i * 1.2), rad + i * .8,
                              rad + i * .8);
        }
    };
    auto sparkle = [&](int x, int y, double s, QColor c) {
        p.save();
        p.translate(x, y);
        p.scale(s, s);
        QPainterPath a;
        a.moveTo(0, -1);
        a.quadTo(.075, -.075, 1, 0);
        a.quadTo(.075, .075, 0, 1);
        a.quadTo(-.075, .075, -1, 0);
        a.quadTo(-.075, -.075, 0, -1);
        p.fillPath(a, c);
        p.restore();
    };
    sparkle(-94, -54, 11, QColor("#8B77F7"));
    sparkle(105, 43, 8, QColor("#70B5FD"));
    sparkle(113, -37, 6, QColor("#AC9CFD"));
    rect(-121, 21, 7, 7, 3.5, QColor("#A99BF5"));
    rect(77, 75, 6, 6, 3, QColor("#F5AE7C"));
    p.save();
    p.translate(-1, 0);
    p.rotate(-11);
    QLinearGradient sheet(-65, -80, 65, 72);
    sheet.setColorAt(0, QColor("#A696FC"));
    sheet.setColorAt(1, QColor("#6459E9"));
    rect(-56, -70, 116, 141, 15, sheet);
    p.restore();

    p.save();
    p.translate(14, -4);
    p.rotate(8);
    shadow(QRectF(-57, -74, 114, 145), 15, QColor("#403190"));
    QLinearGradient paper(-43, -70, 52, 80);
    paper.setColorAt(.1, Qt::white);
    paper.setColorAt(1, QColor("#EBEAFE"));
    rect(-57, -74, 114, 145, 15, paper);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 195), 1.6));
    p.drawRoundedRect(QRectF(-56, -73, 112, 143), 15, 15);
    rect(-38, -50, 34, 7, 3.5, QColor("#8E7AF6"));
    for (int i = 0; i < 5; ++i)
        rect(-38, -29 + 15 * i, i == 4 ? 50 : (i == 1 ? 69 : 77), 5.8, 3, QColor("#D4D3F3"));
    p.restore();

    p.save();
    p.translate(-46, 31);
    p.rotate(-7);
    shadow(QRectF(-48, -32, 96, 65), 18, QColor("#4932B0"));
    QLinearGradient violet(-40, -34, 45, 31);
    violet.setColorAt(0, QColor("#A084FF"));
    violet.setColorAt(.5, QColor("#7759F9"));
    violet.setColorAt(1, QColor("#5144DE"));
    rect(-48, -32, 96, 65, 18, violet);
    p.setPen(QPen(QColor(255, 255, 255, 110), 1.2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(-47, -31, 94, 63), 17, 17);
    const int heights[] = {5, 12, 21, 11, 32, 18, 26, 12, 4};
    for (int j = 0; j < 9; ++j) {
        p.setPen(QPen(j == 4 ? QColor("#BEFFEB") : Qt::white, 4.5, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(-31.2 + j * 7.8, -heights[j] * .5), QPointF(-31.2 + j * 7.8, heights[j] * .5));
    }
    p.restore();

    p.save();
    p.translate(69, -47);
    shadow(QRectF(-21, -21, 42, 42), 21, QColor("#8D528A"));
    QLinearGradient orange(-12, -19, 14, 18);
    orange.setColorAt(0, QColor("#FFCA89"));
    orange.setColorAt(1, QColor("#FF8567"));
    rect(-21, -21, 42, 42, 21, orange);
    p.setPen(QPen(Qt::white, 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(QPolygonF{QPointF(-8, 0), QPointF(-2, 6), QPointF(9, -6)});
    p.restore();
}

Timeline::Timeline() : QSlider(Qt::Horizontal) {
    setFixedHeight(32);
    setMouseTracking(true);
    setAccessibleName("音频时间轴");
}
Timeline::~Timeline() { stopReader(); }
void Timeline::stopReader() {
    if (!reader)
        return;
    reader->disconnect(this);
    if (reader->state() != QProcess::NotRunning) {
        reader->kill();
        reader->waitForFinished(800);
    }
    delete reader;
    reader = nullptr;
}
void Timeline::load(const QString &path) {
    stopReader();
    peaks.clear();
    count = peak = 0;
    update();
    const auto ff = QCoreApplication::applicationDirPath() + "/tools/ffmpeg.exe";
    if (!QFileInfo(path).isFile() || !QFileInfo::exists(ff))
        return;
    reader = new QProcess(this);
#ifdef Q_OS_WIN
    reader->setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a) {
        a->flags |= CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS;
    });
#endif
    reader->setStandardErrorFile(QProcess::nullDevice());
    connect(reader, &QProcess::readyReadStandardOutput, this, [this] { appendAudio(); });
    connect(reader, &QProcess::finished, this, [this] {
        appendAudio();
        update();
    });
    // A 50 ms peak envelope, kept in memory only. Playback and export never depend on this preview.
    reader->start(ff,
                  {"-nostdin", "-v", "error", "-threads", "1", "-i", path, "-map", "0:a:0", "-vn", "-ac", "1",
                   "-ar", "4000", "-f", "u8", "pipe:1"},
                  QIODevice::ReadOnly);
}
void Timeline::appendAudio() {
    const auto buf = reader->readAllStandardOutput();
    for (unsigned char sample : buf) {
        peak = qMax(peak, std::abs(int(sample) - 128));
        if (++count == 200) {
            peaks.append(quint8(peak));
            peak = count = 0;
        }
    }
}
void Timeline::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const double xMax = width() - 12, cy = height() * .5,
                 played = maximum() > 0 ? double(value()) / maximum() : 0;
    const double x = 6 + played * xMax;
    p.setPen(Qt::NoPen);
    if (!peaks.isEmpty() && (!reader || reader->state() == QProcess::NotRunning)) {
        const int bars = qMax(1, int(xMax / 3.7));
        for (int j = 0; j < bars; ++j) {
            const int start = int(j * peaks.size() / bars), end = int((j + 1) * peaks.size() / bars);
            int high = 0;
            for (int i = start; i < qMax(start + 1, end) && i < peaks.size(); ++i)
                high = qMax(high, int(peaks[i]));
            const double h = 2.5 + (height() - 6) * std::pow(high / 128., .65);
            const double bx = 6 + (j + .5) * xMax / bars;
            p.setBrush(color(bx < x ? "accent" : "wave"));
            p.drawRoundedRect(QRectF(bx - 1.1, cy - h / 2, 2.2, h), 1.1, 1.1);
        }
        p.setBrush(color("accent"));
        p.drawRoundedRect(QRectF(x - 1.4, 1, 2.8, height() - 2), 1.4, 1.4);
    } else {
        p.setBrush(color("track"));
        p.drawRoundedRect(QRectF(6, cy - 2, xMax, 4), 2, 2);
        if (isEnabled()) {
            p.setBrush(color("accent"));
            p.drawRoundedRect(QRectF(6, cy - 2, x - 6, 4), 2, 2);
            p.drawEllipse(QPointF(x, cy), 5., 5.);
        }
    }
}
void Timeline::mouseMoveEvent(QMouseEvent *e) {
    if (maximum() > 0 && !isSliderDown()) {
        const int sec =
            QStyle::sliderValueFromPosition(0, maximum(), int(e->position().x()) - 6, width() - 12) / 1000;
        QToolTip::showText(e->globalPosition().toPoint(),
                           QString("%1:%2:%3")
                               .arg(sec / 3600, 2, 10, QChar('0'))
                               .arg(sec / 60 % 60, 2, 10, QChar('0'))
                               .arg(sec % 60, 2, 10, QChar('0')),
                           this);
    }
    QSlider::mouseMoveEvent(e);
}
} // namespace ui

void Cover::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(rect(), 12, 12);
    p.setClipPath(clip);
    if (!frame.isNull()) {
        p.fillRect(rect(), QColor("#101222"));
        QRect target(QPoint(0, 0), frame.size().scaled(size(), Qt::KeepAspectRatio));
        target.moveCenter(rect().center());
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        p.drawImage(target, frame);
        return;
    }
    const int w = width(), h = height();
    QLinearGradient bg(0, 0, w, h);
    bg.setColorAt(0, QColor("#161337"));
    bg.setColorAt(.5, QColor("#29215F"));
    bg.setColorAt(1, QColor("#111733"));
    p.fillRect(rect(), bg);
    auto halo = [&](double x, double y, double r, QColor c) {
        QRadialGradient g(w * x, h * y, w * r);
        g.setColorAt(0, c);
        c.setAlpha(0);
        g.setColorAt(1, c);
        p.fillRect(rect(), g);
    };
    halo(.18, .45, .44, QColor(85, 99, 255, 106));
    halo(.85, .3, .43, QColor(148, 73, 242, 123));
    const double mid = h * (caption.isEmpty() ? .50 : .435);
    for (int band = 0; band < 2; ++band) {
        for (int j = 0; j < 39; ++j) {
            const double t = j / 38.;
            QPainterPath curve;
            for (int i = 0; i <= 160; ++i) {
                double u = i / 160.;
                double a = band == 0 ? std::sin(9 * u - 1.6 + t * 1.95) * std::sin(3.9 * u + .5 + t)
                                     : std::sin(10.4 * u + 1.65 - t * 2.1) * std::cos(3.7 * u - .9 - t * .9);
                double y = mid + h * .27 * a * (.65 + t * .7);
                if (i == 0)
                    curve.moveTo(0, y);
                else
                    curve.lineTo(u * w, y);
            }
            QColor c = band ? QColor(228, 157, 255) : QColor(131, 209, 255);
            c.setAlpha(13 + int(33 * t));
            p.setPen(QPen(c, .8));
            p.drawPath(curve);
        }
    }
    QLinearGradient bars(w * .17, 0, w * .83, 0);
    bars.setColorAt(0, QColor("#92CDFF"));
    bars.setColorAt(.5, Qt::white);
    bars.setColorAt(1, QColor("#EEBEFF"));
    for (int j = -17; j <= 17; ++j) {
        const double u = j / 17., x = w * (.5 + .327 * u);
        const double amp = std::pow(std::cos(u * 1.45), 1.8) *
                           (.26 + .74 * std::pow(std::cos(13.7 * u + .15) * std::cos(4.7 * u + .2), 2));
        const double y = qMin(49., h * .24) * amp;
        p.setPen(QPen(bars, qBound(2., w / 108., 4.), Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x, mid - y), QPointF(x, mid + y));
    }
    if (!caption.isEmpty()) {
        p.setPen(QColor("#E2E2FF"));
        QFont f = font();
        f.setPixelSize(12);
        p.setFont(f);
        p.drawText(QRect(0, int(h * .76) - 8, w, 24), Qt::AlignCenter, caption);
    }
}
