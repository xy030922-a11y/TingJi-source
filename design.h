#pragma once
#include <QtWidgets>
#include <QSvgRenderer>
namespace ui {
inline QIcon mark(QString id, QString ink = "#435368", int size = 20) {
    static const QMap<QString, QString> paths{
        {"open", "M3 19V5h7l2 3h9v11z M3 11h18"},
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
        {"back", "M9 3L4 7L9 11M4 7H14A7 7 0 1 1 8 17"},
        {"next", "M15 3L20 7L15 11M20 7H10A7 7 0 1 0 16 17"},
        {"help", "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12 M9 9A3 3 0 1 1 13 12Q12 12 12 14M12 17V17.1"},
        {"lock", "M6 10H18V20H6Z M8 10V7A4 4 0 0 1 16 7V10 M12 14V16"},
        {"clock", "M21 12A9 9 0 1 1 3 12A9 9 0 1 1 21 12 M12 7V12L15 14"},
        {"book", "M12 6Q8 3 3 5V19Q8 17 12 20Q16 17 21 19V5Q16 3 12 6V20"},
        {"edit", "M5 16L17 4L20 7L8 19L4 20Z M14 7L17 10"}};
    bool solid = id == "play" || id == "pause" || id == "stop";
    const auto svg =
        QString("<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'><path d='%1' stroke='%2' "
                "fill='%3' stroke-linecap='round' stroke-linejoin='round' stroke-width='1.8'/></svg>")
            .arg(paths.value(id), ink, solid ? ink : "none");
    QSvgRenderer renderer(svg.toUtf8());
    QPixmap pix(size * 2, size * 2);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    renderer.render(&p);
    p.end();
    pix.setDevicePixelRatio(2);
    return QIcon(pix);
}
inline QLabel *label(const QString &s, const QString &style = "muted") {
    auto *l = new QLabel(s);
    l->setTextFormat(Qt::PlainText);
    l->setObjectName(style);
    return l;
}
inline QPushButton *btn(QString text, QString id = {}, QString style = "btn", QString color = "#415069") {
    auto *b = new QPushButton(text);
    b->setCursor(Qt::PointingHandCursor);
    b->setObjectName(style);
    b->setAutoDefault(false);
    if (!id.isEmpty()) {
        b->setIcon(mark(id, color));
        b->setIconSize(QSize(17, 17));
    }
    return b;
}
class Choice final : public QComboBox {
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter p(this);
        const int x = width() - 18, y = height() / 2;
        p.setPen(QPen(isEnabled() ? QColor("#507186") : QColor("#A9BBC3"), 1.7, Qt::SolidLine, Qt::RoundCap));
        p.setRenderHint(QPainter::Antialiasing);
        p.drawLine(x - 4, y - 2, x, y + 2);
        p.drawLine(x, y + 2, x + 4, y - 2);
    }
};
inline QComboBox *combo(QStringList labels) {
    auto *c = new Choice;
    c->addItems(labels);
    c->setCursor(Qt::PointingHandCursor);
    return c;
}
inline QHBoxLayout *line(int spacing = 8) {
    auto *h = new QHBoxLayout;
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(spacing);
    return h;
}
inline QFrame *rule() {
    auto *f = new QFrame;
    f->setFixedHeight(1);
    f->setStyleSheet("background:#E6EBEF; border:0;");
    return f;
}
inline QWidget *space(QLayout *layout, int h, int v) {
    auto *w = new QWidget;
    layout->setContentsMargins(h, v, h, v);
    w->setLayout(layout);
    return w;
}
inline QLabel *icon(QString id, QString color = "#0B8378", int sz = 18) {
    auto *l = new QLabel;
    l->setPixmap(mark(id, color, sz).pixmap(sz, sz));
    l->setFixedSize(sz, sz);
    return l;
}
inline void applyStyle() {
    qApp->setStyle("Fusion");
    qApp->setPalette(qApp->style()->standardPalette());
    qApp->setStyleSheet(R"CSS(
    * {font-family: "Microsoft YaHei UI","Microsoft YaHei","Segoe UI"; font-size:14px;color:#203046;outline:0;}
    QMainWindow, QDialog {background:#F3F6F8;}
    QToolTip {background:#1D3443;color:white;padding:5px;border:none;}
    #bar, #card {background:#fff;border:1px solid #DFE6EB;border-radius:13px;}
    #bar {border-radius:0;border-width:0 0 1px 0;}
    #title {font-size:21px;font-weight:700;letter-spacing:1px;color:#132D3C;}
    #head {font-size:16px;font-weight:700;color:#182E42;}
    #hero {font-size:20px;font-weight:700;color:#18394B;}
    #muted {font-size:13px;color:#66798B;}
    #small {font-size:12px;color:#6A7E91;}
    #teal {color:#08796D;font-size:13px;font-weight:600;}
    #badge {background:#E9F7F2;color:#087666;border-radius:9px;padding:4px 10px;font-size:12px;}
    #hint {background:#F5F8FA;color:#586B7F;border-radius:7px;padding:8px 10px;font-size:12px;}
    #foot {background:#F8FAFB;border:0;border-radius:10px;}
    QPushButton {border:1px solid #D7E0E6;background:white;padding:7px 13px;border-radius:7px;font-weight:500;min-height:19px;}
    QPushButton:hover,QPushButton:focus {background:#F1F8F7;border-color:#73B7AD;color:#06766C;}
    QPushButton:pressed {background:#DDEEEB;}
    QPushButton:disabled {color:#A0ADBB;background:#F6F8FA;border-color:#E8EDF2;}
    QPushButton#primary, QPushButton#round {background:#0A8275;color:#fff;border-color:#0A8275;font-weight:600;}
    QPushButton#primary:hover, QPushButton#round:hover {background:#076B62;border-color:#076B62;}
    QPushButton#primary:disabled, QPushButton#round:disabled {background:#B4D4D0;color:#F7FAFA;border-color:#B4D4D0;}
    QPushButton#round {border-radius:17px;padding:0;}
    QPushButton#danger {color:#B34340;background:#FFF6F3;border-color:#ECC5C1;}
    QPushButton#flat {background:transparent;border:1px solid transparent;padding:5px 6px;color:#456276;font-size:13px;}
    QPushButton#flat:hover {background:#EAF4F3;color:#087566;}
    QPushButton#flat:disabled {color:#B8C4CA;}
    QPushButton#filter {font-size:13px;padding:6px 10px;}
    QPushButton#filter:checked {border-color:#F4C575;background:#FFF6E7;color:#955915;}
    QPushButton::menu-indicator {width:0;height:0;}
    QLineEdit, QComboBox, QPlainTextEdit, QDoubleSpinBox {
        background:#FBFCFD;border:1px solid #D9E2E9;border-radius:7px;padding:6px 10px;min-height:20px;selection-background-color:#148D82;}
    QLineEdit:focus, QComboBox:focus, QPlainTextEdit:focus {border-color:#37A294;background:white;}
    QComboBox::drop-down {border:0;width:24px;}
    QComboBox:disabled,QLineEdit:disabled {color:#9BAAB6;background:#F3F5F7;}
    QComboBox QAbstractItemView, QMenu {padding:6px;background:#fff;border:1px solid #D9E2E9;selection-color:#087568;selection-background-color:#EAF6F3;}
    QMenu::item {padding:8px 21px 8px 14px;}
    QMenu::item:selected {background:#EDF7F5;color:#0A8275;}
    QMenu::separator {height:1px;margin:4px;background:#E8EDF1;}
    QTableView {border:none;background:white;gridline-color:transparent;selection-background-color:#EDF8F6;}
    QHeaderView::section {background:#F1F5F7;font-size:12px;font-weight:500;color:#64798A;padding:8px 6px;border:none;}
    QScrollBar:vertical {width:10px;background:transparent;margin:2px;}
    QScrollBar::handle:vertical {background:#CFD9E0;border-radius:3px;min-height:40px;}
    QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {height:0;}
    QSlider::groove:horizontal {height:5px;background:#DCE6EA;border-radius:2px;}
    QSlider::sub-page:horizontal {background:#169287;border-radius:2px;}
    QSlider::handle:horizontal {background:#0E8C7E;width:13px;height:13px;border-radius:6px;margin:-4px 0;}
    QProgressBar {background:#E7EFEE;border:none;border-radius:3px;}
    QProgressBar::chunk {background:#13988B;border-radius:3px;}
    QCheckBox {spacing:8px;font-size:13px;}
    QCheckBox:disabled {color:#95A5B0;}
    QCheckBox::indicator {width:15px;height:15px;background:white;border:1px solid #B5C6CC;border-radius:4px;}
    QCheckBox::indicator:checked {background:#118675;border:3px solid #B5E1D9;width:11px;height:11px;}
    QCheckBox::indicator:disabled {border-color:#DFE6EA;background:#ECF1F4;}
    QSplitter::handle {background:transparent;}
    )CSS");
}
} // namespace ui

class Cover final : public QWidget {
public:
    QString caption;
    QImage frame;
    std::function<void()> onClick;
    explicit Cover(QWidget *parent = nullptr) : QWidget(parent) { setCursor(Qt::PointingHandCursor); }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && onClick)
            onClick();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        int w = width(), h = height();
        if (!frame.isNull()) {
            QPainterPath clip;
            clip.addRoundedRect(rect(), 10, 10);
            p.setClipPath(clip);
            p.fillRect(rect(), QColor("#102935"));
            QRect target(QPoint(0, 0), frame.size().scaled(size(), Qt::KeepAspectRatio));
            target.moveCenter(rect().center());
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            p.drawImage(target, frame);
            return;
        }
        QLinearGradient g(0, 0, w, h);
        g.setColorAt(0, QColor("#122D40"));
        g.setColorAt(1, QColor("#0D4447"));
        p.setPen(Qt::NoPen);
        p.setBrush(g);
        p.drawRoundedRect(rect(), 10, 10);
        p.setClipRect(rect().adjusted(1, 8, -1, -8));
        for (int i = -27; i <= 27; ++i) {
            qreal f = i / 27.;
            double amp = (.15 + .85 * std::pow(std::cos(f * 1.57), 2)) *
                         (.32 + .68 * std::pow(std::sin(17 * f + .65) * std::cos(9 * f - .3), 2));
            p.setPen(QPen(QColor(104, 227, 196, 115 + int(105 * (1 - std::abs(f)))), std::max(2., w / 122.),
                          Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(w * .5 + f * w * .43, h * .39 - amp * h * .235),
                       QPointF(w * .5 + f * w * .43, h * .39 + amp * h * .235));
        }
        p.setPen(QColor("#E6FAF6"));
        p.drawText(QRect(0, int(h * .68), w, 26), Qt::AlignCenter,
                   caption.isEmpty() ? "点击选择，或拖入音视频" : caption);
    }
};
