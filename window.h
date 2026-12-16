#pragma once
#include <QtWidgets>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoSink>
#include <QProcess>
#include <QTemporaryDir>
#include <memory>
class Cover;
namespace ui {
class ModeTabs;
class Timeline;
class DropArea;
} // namespace ui
struct Cue {
    qint64 a = 0, b = 0;
    QString who, text, reason, alt, chapter;
    bool review = false;
    QJsonObject json() const;
};
inline QString appDir() { return QCoreApplication::applicationDirPath(); }
inline QString stamp(qint64 ms) {
    ms = qMax<qint64>(0, ms) / 1000;
    return QString("%1:%2:%3")
        .arg(ms / 3600, 2, 10, QChar('0'))
        .arg(ms / 60 % 60, 2, 10, QChar('0'))
        .arg(ms % 60, 2, 10, QChar('0'));
}
class Window final : public QMainWindow {
public:
    explicit Window();
    ~Window() override;
    void openPath(const QString &path);
    void smoke(const QString &path, const QString &dir, const QString &mode);
    QStringList names() const;
    QString searchTerm() const { return find->text().trimmed(); }
    QList<Cue> cues;
    int active = -1;
    void fail(QString message);

protected:
    void dragEnterEvent(QDragEnterEvent *) override;
    void dropEvent(QDropEvent *) override;
    void dragLeaveEvent(QDragLeaveEvent *) override;
    void closeEvent(QCloseEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *, QEvent *) override;

private:
    QWidget *topBar(), *leftPane(), *rightPane();
    void setupPlayer(), choose(), setMedia(QString), play(int), sync(qint64), refreshVideo();
    void updateMode(), updateControls(), updateDetail(), count(), rebuild(int row = -1), filter(), fitRows();
    void editTerms(), rename(), editTime(), replace(), insertCue(), removeCue(), review(int), showHelp();
    void dirty(bool value = true), closeEditor();
    bool mayLeave();
    void start(), requestExport(), runJob(QJsonObject), pipe(), finished(int), cancel();
    void doExport(QString, QJsonArray);
    QJsonObject project() const;
    bool loadProject(const QString &, bool = false), saveTo(const QString &), save(bool as = false);
    void finishTest(QString);
    QString source, currentFile, terms, exportDir, op, jobError, smokeDir;
    QJsonObject meta;
    QByteArray buffer, errors;
    QJsonArray savedFiles;
    bool changed = false, loading = false, cancelled = false, closing = false, autoStart = false,
         hasVideo = false;
    int pendingRow = -1;
    qint64 stopAt = -1;
    void *jobHandle = nullptr;
    std::unique_ptr<QTemporaryDir> scratch;
    QProcess *child = nullptr;
    QMediaPlayer *player = new QMediaPlayer(this);
    QAudioOutput *audio = new QAudioOutput(this);
    QStackedWidget *preview = nullptr, *pages = nullptr;
    QVideoSink *video = nullptr;
    Cover *cover = nullptr;
    ui::Timeline *seek = nullptr;
    ui::ModeTabs *mode = nullptr;
    ui::DropArea *dropArea = nullptr;
    QWidget *editTools = nullptr, *footer = nullptr, *shortcuts = nullptr, *progressArea = nullptr;
    QPushButton *theme = nullptr, *openProject = nullptr, *rewind = nullptr, *ahead = nullptr;
    QLabel *phase = nullptr, *fileSummary = nullptr;
    QProgressBar *mainProgress = nullptr;
    QLineEdit *find = nullptr;
    QTableWidget *table = nullptr;
    QProgressBar *progress = nullptr;
    QComboBox *speed = nullptr, *speakers = nullptr, *language = nullptr;
    QCheckBox *green = nullptr;
    QPushButton *open = nullptr, *saveButton = nullptr, *exportButton = nullptr, *playback = nullptr,
                *run = nullptr, *halt = nullptr, *reviewOnly = nullptr, *menuButton = nullptr,
                *dictionary = nullptr, *importBtn = nullptr, *swap = nullptr, *accept = nullptr,
                *relink = nullptr;
    QLabel *file = nullptr, *clockLabel = nullptr, *modeHint = nullptr, *badge = nullptr, *detail = nullptr,
           *status = nullptr, *percentage = nullptr, *emptyTitle = nullptr, *emptyBody = nullptr,
           *subtitle = nullptr;
    QMenu *actionMenu = nullptr;
    QTimer *resizeTimer = new QTimer(this);
    QVBoxLayout *leftLayout = nullptr, *mediaLayout = nullptr, *settingsLayout = nullptr;
    bool compact = false;
};
