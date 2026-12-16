#pragma once
#include <QtWidgets>
#include <functional>

namespace ui {
bool dark();
QString tone(const QString &role);
inline QColor color(const QString &role) { return QColor(tone(role)); }
void applyStyle(bool night);
QIcon brand();
QIcon mark(QString id, QString ink = "ink", int size = 20);
QLabel *icon(QString id, QString ink = "accent", int size = 19);
QLabel *label(const QString &s, const QString &style = "muted");
QPushButton *btn(QString text, QString id = {}, QString style = "btn", QString ink = "ink");
QComboBox *combo(QStringList labels);
QFrame *rule();
QWidget *space(QLayout *layout, int h, int v);
QHBoxLayout *line(int spacing = 8);
QCheckBox *toggle(const QString &text);
QColor speakerColor(const QString &name, bool background = false);

// Keep the same currentIndex API used for project settings and worker jobs.
class ModeTabs final : public QWidget {
    QButtonGroup group;

public:
    std::function<void()> changed;
    ModeTabs();
    int currentIndex() const { return group.checkedId(); }
    void setCurrentIndex(int index);
};

class DropArea final : public QWidget {
public:
    bool drag = false;
    void paintEvent(QPaintEvent *) override;
};
class Illustration final : public QWidget {
public:
    Illustration();
    void paintEvent(QPaintEvent *) override;
};

class Timeline final : public QSlider {
    QProcess *reader = nullptr;
    QVector<quint8> peaks;
    int count = 0, peak = 0;
    void stopReader();
    void appendAudio();

public:
    Timeline();
    ~Timeline() override;
    void load(const QString &localPath);
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
};
} // namespace ui

class Cover final : public QWidget {
public:
    QString caption;
    QImage frame;
    std::function<void()> onClick;
    explicit Cover(QWidget *parent = nullptr) : QWidget(parent) { setCursor(Qt::PointingHandCursor); }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && onClick)
            onClick();
    }
    void paintEvent(QPaintEvent *) override;
};
