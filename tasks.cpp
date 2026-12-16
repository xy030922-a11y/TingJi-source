#include "window.h"
#include "design.h"
#include <windows.h>
using namespace ui;
namespace {
const QStringList modes = {"fast", "standard", "high"};
const QStringList speakerCodes = {"pair", "two", "three", "four", "auto", "single"};
const QStringList langs = {"zh", "auto", "en", "ja", "ko", "yue"};
bool highReady() {
    const auto dir = appDir() + "/models/qwen/";
    return QFileInfo(dir + "Qwen3-ASR-1.7B-Q8_0.gguf").size() == 2165035232LL &&
           QFileInfo(dir + "mmproj-Qwen3-ASR-1.7B-Q8_0.gguf").size() == 355709376;
}
QString native(QString path) { return QDir::toNativeSeparators(path); }
QString baseName(QString source) { return QFileInfo(source).completeBaseName() + " 会议转写"; }
void releaseJob(void *&h) {
    if (h) {
        CloseHandle(static_cast<HANDLE>(h));
        h = nullptr;
    }
}
} // namespace
QJsonObject Cue::json() const {
    return {{"start", a / 1000.}, {"end", b / 1000.}, {"who", who}, {"text", text},
            {"review", review},   {"reason", reason}, {"alt", alt}, {"chapter", chapter}};
}
QJsonObject Window::project() const {
    QJsonArray list;
    for (const auto &c : cues)
        list.append(c.json());
    auto o = meta;
    o["format"] = "tingji-1";
    o["source"] = source;
    o["segments"] = list;
    o["mode"] = modes.value(mode->currentIndex());
    o["speakers"] = speakerCodes.value(speakers->currentIndex());
    o["language"] = langs.value(language->currentIndex());
    o["terms"] = terms;
    o["green"] = green->isChecked();
    return o;
}
void Window::dirty(bool value) {
    changed = value;
    setWindowTitle((value ? "* " : QString()) + (source.isEmpty()
                                                     ? "听记  ·  本地音视频转写"
                                                     : QFileInfo(source).fileName() + "  —  听记"));
}
void Window::closeEditor() {
    if (table->isAncestorOf(QApplication::focusWidget()))
        table->setFocus(Qt::OtherFocusReason);
}
bool Window::mayLeave() {
    closeEditor();
    if (!changed)
        return true;
    auto answer = QMessageBox::question(this, "保存当前工程", "当前转写稿有尚未保存的修改，是否先保存工程？",
                                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                                        QMessageBox::Save);
    return answer == QMessageBox::Discard || (answer == QMessageBox::Save && save());
}
bool Window::saveTo(const QString &path) {
    QSaveFile out(path);
    auto bytes = QJsonDocument(project()).toJson(QJsonDocument::Indented);
    if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit()) {
        fail("工程保存失败，请检查权限与磁盘空间。\n" + out.errorString());
        return false;
    }
    currentFile = path;
    dirty(false);
    status->setText("已保存  ·  " + QFileInfo(path).fileName());
    return true;
}
bool Window::save(bool as) {
    closeEditor();
    if (cues.isEmpty())
        return false;
    QString path = currentFile;
    if (as || path.isEmpty()) {
        path = QFileDialog::getSaveFileName(
            this, "保存听记工程",
            path.isEmpty() ? QFileInfo(source).absolutePath() + "/" + baseName(source) + ".tingji" : path,
            "听记工程 (*.tingji)");
        if (path.isEmpty())
            return false;
        if (!path.endsWith(".tingji", Qt::CaseInsensitive))
            path += ".tingji";
    }
    return saveTo(path);
}
bool Window::loadProject(const QString &path, bool converted) {
    QFile f(path);
    QJsonParseError err{};
    if (!f.open(QIODevice::ReadOnly)) {
        fail("无法读取工程文件。\n" + f.errorString());
        return false;
    }
    auto obj = QJsonDocument::fromJson(f.readAll(), &err).object();
    auto list = obj["segments"].toArray();
    if (err.error != QJsonParseError::NoError || obj["format"].toString() != "tingji-1" || list.isEmpty()) {
        fail("无法打开此工程，请选择完整的 .tingji 工程文件。");
        return false;
    }
    QList<Cue> loaded;
    for (const auto &v : list) {
        auto j = v.toObject();
        double a = j["start"].toDouble(-1), b = j["end"].toDouble(-1);
        if (a < 0 || b <= a || b > 2000000 || (!loaded.isEmpty() && qRound64(a * 1000) < loaded.last().a) ||
            j["text"].toString().isEmpty()) {
            fail("工程中包含无效的发言或时间，请检查文件。");
            return false;
        }
        loaded.append(Cue{qRound64(a * 1000), qRound64(b * 1000), j["who"].toString("发言人"),
                          j["text"].toString(), j["reason"].toString(), j["alt"].toString(),
                          j["chapter"].toString(), j["review"].toBool()});
    }
    QString src = obj["source"].toString();
    // Only access local media. Network URLs in project files are ignored.
    src = QDir::fromNativeSeparators(src);
    if (!QDir::isAbsolutePath(src) || src.startsWith("//") || src.contains("://"))
        src.clear();
    loading = true;
    meta = obj;
    meta.remove("segments");
    cues = std::move(loaded);
    terms = obj["terms"].toString();
    mode->setCurrentIndex(qMax(0, int(modes.indexOf(obj["mode"].toString("standard")))));
    language->setCurrentIndex(qMax(0, int(langs.indexOf(obj["language"].toString("zh")))));
    speakers->setCurrentIndex(
        mode->currentIndex() == 0 ? 0 : qMax(0, int(speakerCodes.indexOf(obj["speakers"].toString("pair")))));
    green->setChecked(obj["green"].toBool());
    find->clear();
    reviewOnly->setChecked(false);
    currentFile = converted ? QString() : path;
    if (source != src || !converted)
        setMedia(src);
    dirty(converted);
    updateMode();
    rebuild(0);
    if (converted) {
        QString label = QString("已转写 %1 条  ·  用时 %2  ·  请保存工程")
                            .arg(cues.size())
                            .arg(stamp(qRound64(1000 * obj["elapsed"].toDouble())));
        status->setText(label);
        if (obj["green"].toBool() && !obj["visualUsed"].toBool())
            status->setText(label + "  ·  未匹配到可靠绿框");
    }
    return true;
}
void Window::choose() {
    const auto p = QFileDialog::getOpenFileName(
        this, "打开音视频或工程", source.isEmpty() ? QString() : QFileInfo(source).absolutePath(),
        "音视频与工程 (*.tingji *.mp4 *.mov *.mkv *.avi *.wmv *.webm *.wav *.mp3 *.m4a *.ogg *.flac *.aac "
        "*.wma *.opus *.m4v *.ts);;听记工程 (*.tingji);;全部文件 (*)");
    if (!p.isEmpty())
        openPath(p);
}
void Window::openPath(const QString &path) {
    if (child || !mayLeave())
        return;
    QFileInfo info(path);
    if (!info.isFile())
        return fail("没有找到文件，请重新选择。");
    if (info.suffix().compare("tingji", Qt::CaseInsensitive) == 0) {
        loadProject(info.absoluteFilePath());
        return;
    }
    currentFile.clear();
    meta = {};
    cues.clear();
    loading = true;
    find->clear();
    reviewOnly->setChecked(false);
    setMedia(info.absoluteFilePath());
    dirty(false);
    rebuild();
    updateMode();
}
void Window::dragEnterEvent(QDragEnterEvent *e) {
    if (!child && e->mimeData()->hasUrls() && e->mimeData()->urls().first().isLocalFile()) {
        dropArea->drag = true;
        dropArea->update();
        e->acceptProposedAction();
    }
}
void Window::dragLeaveEvent(QDragLeaveEvent *e) {
    dropArea->drag = false;
    dropArea->update();
    e->accept();
}
void Window::dropEvent(QDropEvent *e) {
    dropArea->drag = false;
    dropArea->update();
    if (!child && e->mimeData()->hasUrls()) {
        openPath(e->mimeData()->urls().first().toLocalFile());
        e->acceptProposedAction();
    }
}
void Window::updateMode() {
    const int which = mode->currentIndex();
    QString hint;
    if (which == 0)
        hint = "按语音停顿快速分段，适合只需要文字的录音。";
    else if (which == 1)
        hint = speakers->currentIndex() == 0 ? "按声纹分组，参考音高标注男女声。相近声线、插话请回听确认。"
                                             : "使用本地识别和声纹模型，自动标记需要回听的片段。";
    else
        hint = highReady() ? "Qwen3-ASR 已就绪。两次识别差异较大时会提示复核。"
                           : "首次使用需要下载 2.52 GB 高精度模型，下载后可离线使用。";
    modeHint->setText(hint);
    mode->setToolTip(hint);
    dictionary->setText(terms.isEmpty() ? " 术语表" : QString(" 术语表 (%1)").arg(terms.count('\n') + 1));
    updateControls();
}
void Window::updateControls() {
    bool free = !child, exists = QFileInfo(source).isFile(), has = !cues.isEmpty(),
         fast = mode->currentIndex() == 0;
    open->setEnabled(free);
    saveButton->setEnabled(free && has);
    exportButton->setEnabled(free && has);
    find->setEnabled(has);
    reviewOnly->setEnabled(has);
    menuButton->setEnabled(has && free);
    playback->setEnabled(exists);
    seek->setEnabled(exists);
    dictionary->setEnabled(free);
    mode->setEnabled(free);
    speakers->setEnabled(free && !fast);
    language->setEnabled(free);
    green->setEnabled(free && !fast && speakers->currentIndex() < 2);
    relink->setVisible(has);
    relink->setEnabled(free);
    bool need = mode->currentIndex() == 2 && !highReady();
    run->setText(need ? " 下载模型并转写" : (has ? " 重新转写" : " 开始转写"));
    run->setEnabled(free && exists);
    run->setVisible(free);
    halt->setVisible(!free && op != "export");
    percentage->setVisible(!free);
    progress->setVisible(!free);
    modeHint->setVisible(free && !compact);
    table->setEditTriggers(free ? QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                                : QAbstractItemView::NoEditTriggers);
    rewind->setEnabled(exists);
    ahead->setEnabled(exists);
    speed->setEnabled(exists);
    badge->setVisible(has);
    editTools->setVisible(has);
    footer->setVisible(has);
    fileSummary->setVisible(!has);
    if (!has) {
        fileSummary->setText(free ? (exists ? "准备就绪" : "等待导入") : "处理中");
        emptyTitle->setText(!free ? (op == "download" ? "准备高精度模型" : "正在转写")
                                  : (exists ? "文件已就绪" : "将音视频拖到这里"));
        const auto selectedMode = QStringList{"快速", "标准", "高精度"}.value(mode->currentIndex());
        const auto parameters = selectedMode + "模式   ·   " +
                                (fast ? "不区分说话人" : speakers->currentText()) + "   ·   " +
                                language->currentText();
        emptyBody->setText(!free    ? "处理期间可继续预览原文件"
                           : exists ? parameters
                                    : "支持 MP4、MOV、MP3、WAV 等常用音视频格式");
        shortcuts->setVisible(free && !compact);
        openProject->setVisible(free);
        openProject->setText(exists ? " 更换文件" : " 打开工程");
        importBtn->setVisible(free);
        const bool playing = player->playbackState() == QMediaPlayer::PlayingState;
        importBtn->setText(exists ? (playing ? " 暂停预览" : " 播放预览") : " 选择音视频");
        importBtn->setIcon(mark(exists ? (playing ? "pause" : "play") : "upload", "white"));
        progressArea->setVisible(!free);
        if (!free)
            phase->setText("准备中…");
    }
    updateDetail();
}
void Window::start() {
    if (child || !QFileInfo(source).isFile())
        return;
    if (!cues.isEmpty()) {
        if (!mayLeave())
            return;
        if (QMessageBox::question(this, "重新转写",
                                  "新结果将替换窗口中的文稿，已保存的工程仍会保留。是否继续？",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
    }
    player->pause();
    if (mode->currentIndex() == 2 && !highReady()) {
        if (!smokeDir.isEmpty())
            return fail("高精度模型缺失");
        if (QMessageBox::question(
                this, "安装高精度模型",
                "将从 ModelScope 下载 Qwen3-ASR 模型（约 2.52 GB），保存在软件目录的 "
                "models/qwen，建议预留至少 5 GB 空间。完成后自动转写，音视频不会上传。继续下载？") !=
            QMessageBox::Yes)
            return;
        autoStart = true;
        runJob({{"action", "download"}});
        return;
    }
    runJob({{"action", "transcribe"},
            {"source", source},
            {"mode", modes[mode->currentIndex()]},
            {"speakers", speakerCodes[speakers->currentIndex()]},
            {"language", langs[language->currentIndex()]},
            {"green", green->isEnabled() && green->isChecked()},
            {"terms", terms}});
}
void Window::requestExport() {
    closeEditor();
    if (child || cues.isEmpty())
        return;
    QDialog dlg(this);
    dlg.setWindowTitle("导出文稿与字幕");
    dlg.setMinimumWidth(495);
    auto *v = new QVBoxLayout(&dlg);
    v->setContentsMargins(22, 22, 22, 22);
    v->setSpacing(13);
    v->addWidget(label("导出全部发言", "head"));
    v->addWidget(label("导出当前工程中的全部校对内容，包括仍标为待复核的条目。"));
    auto *h = line();
    QList<QCheckBox *> options;
    for (auto txt : {"Word 文档", "TXT 文本", "SRT 字幕", "VTT 字幕"}) {
        auto *check = new QCheckBox(txt);
        check->setChecked(options.size() < 3);
        h->addWidget(check);
        options << check;
    }
    v->addLayout(h);
    v->addWidget(label("文件名"));
    auto *name = new QLineEdit(baseName(source));
    v->addWidget(name);
    v->addWidget(label("保存到"));
    auto *folder = new QLineEdit(exportDir.isEmpty() ? native(QFileInfo(source).absolutePath()) : exportDir);
    auto *dest = line();
    auto *browse = btn("浏览");
    dest->addWidget(folder);
    dest->addWidget(browse);
    v->addLayout(dest);
    connect(browse, &QPushButton::clicked, &dlg, [&] {
        auto d = QFileDialog::getExistingDirectory(&dlg, "选择导出文件夹", folder->text());
        if (!d.isEmpty())
            folder->setText(native(d));
    });
    auto *row = line();
    row->addWidget(label("同名文件会自动编号。", "small"));
    row->addStretch();
    auto *ok = btn(" 确认导出", "out", "primary", "white");
    row->addWidget(ok);
    v->addLayout(row);
    connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    if (!dlg.exec())
        return;
    QJsonArray formats;
    QStringList codes = {"docx", "txt", "srt", "vtt"};
    for (int i = 0; i < options.size(); ++i)
        if (options[i]->isChecked())
            formats.append(codes[i]);
    if (formats.isEmpty())
        return fail("请至少选择一种格式。");
    QString stem = name->text().trimmed();
    if (stem.isEmpty() || stem.contains(QRegularExpression(R"([\\/:*?"<>|])")) || stem.endsWith('.'))
        return fail("请使用有效的文件名。");
    if (!QFileInfo(folder->text()).isDir() || !QDir::isAbsolutePath(folder->text()))
        return fail("请选择已存在的输出文件夹。");
    exportDir = folder->text();
    doExport(QDir(exportDir).filePath(stem), formats);
}
void Window::doExport(QString path, QJsonArray formats) {
    QString unique = path;
    auto taken = [&] {
        for (const auto &type : formats)
            if (QFileInfo::exists(unique + "." + type.toString()))
                return true;
        return false;
    };
    for (int i = 2; taken(); ++i)
        unique = path + QString(" (%1)").arg(i);
    runJob({{"action", "export"}, {"project", project()}, {"formats", formats}, {"out", unique}});
}

void Window::runJob(QJsonObject payload) {
    if (child)
        return;
    const auto runtime = appDir() + "/runtime/python.exe", script = appDir() + "/engine/worker.py";
    if (!QFileInfo::exists(runtime) || !QFileInfo::exists(script))
        return fail("缺少运行组件。请把软件包完整解压后，再运行 TingJi.exe。");
    op = payload["action"].toString();
    scratch = std::make_unique<QTemporaryDir>(QDir::tempPath() + "/TingJi-XXXXXX");
    if (!scratch->isValid())
        return fail("无法创建临时工作目录，请检查磁盘空间和写入权限。");
    if (op == "transcribe")
        payload["out"] = scratch->filePath("result.json");
    child = new QProcess(this);
    buffer.clear();
    errors.clear();
    jobError.clear();
    savedFiles = {};
    cancelled = false;
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert("TEMP", native(scratch->path()));
    env.insert("TMP", native(scratch->path()));
    env.insert("PATH", native(appDir()) + ";" + env.value("PATH"));
    child->setProcessEnvironment(env);
    child->setWorkingDirectory(appDir());
    child->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments *args) { args->flags |= CREATE_NO_WINDOW; });
    connect(child, &QProcess::readyReadStandardOutput, this, [this] { pipe(); });
    connect(child, &QProcess::readyReadStandardError, this, [this] {
        errors += child->readAllStandardError();
        errors = errors.right(4000);
    });
    connect(child, &QProcess::finished, this, [this](int code, QProcess::ExitStatus state) {
        finished(state == QProcess::NormalExit ? code : -1);
    });
    connect(child, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            jobError = child->errorString();
            finished(-1);
        }
    });
    connect(child, &QProcess::started, this, [this, payload] {
        // The helper and all its children belong to this application, including the loopback server.
        HANDLE h = CreateJobObjectW(nullptr, nullptr);
        if (h) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION lim{};
            lim.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(h, JobObjectExtendedLimitInformation, &lim, sizeof(lim));
            HANDLE worker =
                OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE, DWORD(child->processId()));
            if (worker && AssignProcessToJobObject(h, worker))
                jobHandle = h;
            else
                CloseHandle(h);
            if (worker)
                CloseHandle(worker);
        }
        child->write(QJsonDocument(payload).toJson(QJsonDocument::Compact));
        child->closeWriteChannel();
    });
    progress->setValue(0);
    percentage->setText("准备中…");
    status->setText(op == "export" ? "正在整理导出文件" : "开始处理");
    updateControls();
    child->start(runtime, {"-B", "-X", "utf8", "-u", script}, QIODevice::ReadWrite);
}
void Window::pipe() {
    if (!child)
        return;
    buffer += child->readAllStandardOutput();
    for (;;) {
        int e = int(buffer.indexOf('\n'));
        if (e < 0)
            break;
        auto msg = QJsonDocument::fromJson(buffer.left(e)).object();
        buffer.remove(0, e + 1);
        if (!msg.contains("percent"))
            continue;
        auto stage = msg["stage"].toString();
        int pct = msg["percent"].toInt();
        progress->setValue(pct);
        status->setText(stage);
        phase->setText(QString("%1%   %2").arg(pct).arg(stage));
        percentage->setText(QString("%1%   %2").arg(pct).arg(stage));
        if (msg.contains("error"))
            jobError = msg["error"].toString();
        if (msg.contains("paths"))
            savedFiles = msg["paths"].toArray();
    }
}
void Window::finished(int code) {
    if (!child)
        return;
    pipe();
    errors += child->readAllStandardError();
    releaseJob(jobHandle);
    child->deleteLater();
    child = nullptr;
    auto folder = std::move(scratch);
    QString task = op;
    op.clear();
    updateMode();
    if (closing) {
        QTimer::singleShot(0, this, &Window::close);
        return;
    }
    if (cancelled) {
        autoStart = false;
        status->setText("任务已取消，原稿已保留");
        return;
    }
    if (code != 0 || !jobError.isEmpty()) {
        autoStart = false;
        auto s = jobError.isEmpty() ? QString::fromUtf8(errors.right(450)).trimmed() : jobError;
        status->setText("处理未完成");
        return fail(s.isEmpty() ? "引擎意外退出，请确认文件和运行组件完整。" : s);
    }
    if (task == "transcribe") {
        if (!loadProject(folder->filePath("result.json"), true))
            return;
        if (!smokeDir.isEmpty()) {
            if (!saveTo(smokeDir + "/test.tingji"))
                return;
            if (!loadProject(currentFile))
                return;
            if (cues.isEmpty() || player->duration() <= 0)
                return fail("无法回读媒体或工程");
            QTimer::singleShot(350, this, [this] {
                grab().save(smokeDir + "/ready.png");
                doExport(smokeDir + "/test", QJsonArray{"docx", "txt", "srt", "vtt"});
            });
        }
    } else if (task == "export") {
        status->setText(QString("已导出 %1 个文件").arg(savedFiles.size()));
        if (!smokeDir.isEmpty())
            return finishTest({});
        QStringList files;
        for (const auto &f : savedFiles)
            files << QFileInfo(f.toString()).fileName();
        QMessageBox box(QMessageBox::Information, "已完成导出", files.join("\n") + "\n\n" + native(exportDir),
                        QMessageBox::Ok, this);
        box.setTextFormat(Qt::PlainText);
        auto *b = box.addButton("打开文件夹", QMessageBox::ActionRole);
        box.exec();
        if (box.clickedButton() == b)
            QDesktopServices::openUrl(QUrl::fromLocalFile(exportDir));
    } else if (task == "download" && autoStart) {
        autoStart = false;
        if (!highReady())
            return fail("模型文件不完整，请重试。");
        runJob({{"action", "transcribe"},
                {"source", source},
                {"mode", "high"},
                {"speakers", speakerCodes[speakers->currentIndex()]},
                {"language", langs[language->currentIndex()]},
                {"green", green->isEnabled() && green->isChecked()},
                {"terms", terms}});
    }
}
void Window::cancel() {
    if (!child)
        return;
    cancelled = true;
    if (jobHandle)
        TerminateJobObject(static_cast<HANDLE>(jobHandle), 1);
    else
        child->kill();
}
void Window::closeEvent(QCloseEvent *e) {
    if (child) {
        if (op != "export" &&
            QMessageBox::question(this, "取消任务", "任务仍在进行。取消任务并关闭窗口？",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) == QMessageBox::Yes) {
            closing = true;
            cancel();
        }
        e->ignore();
        return;
    }
    if (!mayLeave()) {
        closing = false;
        e->ignore();
        return;
    }
    player->stop();
    e->accept();
}
Window::~Window() {
    if (child) {
        child->disconnect(this);
        cancel();
        child->waitForFinished(2500);
    }
    releaseJob(jobHandle);
    player->disconnect(this);
    video->disconnect(this);
    player->stop();
    player->setVideoSink(nullptr);
}
void Window::fail(QString message) {
    if (!smokeDir.isEmpty())
        return finishTest(message);
    QMessageBox box(QMessageBox::Warning, "听记", message, QMessageBox::Ok, this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}
void Window::smoke(const QString &path, const QString &dir, const QString &m) {
    smokeDir = QDir(dir).absolutePath();
    QDir().mkpath(smokeDir);
    audio->setMuted(true);
    openPath(path);
    if (source.isEmpty())
        return;
    if (modes.contains(m))
        mode->setCurrentIndex(int(modes.indexOf(m)));
    if (qEnvironmentVariableIsSet("TINGJI_CHECK_TILES"))
        green->setChecked(true);
    if (m == "ui" && !cues.isEmpty()) {
        QTimer::singleShot(1200, this, [this] {
            if (player->duration() <= 0)
                return fail("媒体预览不可用");
            const auto savedMode = mode->currentIndex();
            const bool originalTheme = dark();
            theme->click();
            if (dark() == originalTheme)
                return fail("外观切换异常");
            theme->click();
            if (dark() != originalTheme || mode->currentIndex() != savedMode)
                return fail("切换后状态异常");
            const auto initial = cues[0].text;
            table->item(0, 2)->setText(initial + "校对测试");
            find->setText("校对测试");
            if (table->isRowHidden(0) || !cues[0].text.endsWith("校对测试") || !changed)
                return fail("编辑或搜索异常");
            find->clear();
            table->item(0, 2)->setText(initial);
            const bool flag = cues[0].review;
            review(0);
            if (cues[0].review == flag)
                return fail("标记异常");
            review(0);
            reviewOnly->setChecked(true);
            for (int i = 0; i < cues.size(); ++i)
                if (table->isRowHidden(i) == cues[i].review)
                    return fail("复核筛选异常");
            reviewOnly->setChecked(false);
            playback->setFocus();
            play(0);
            QTimer::singleShot(1000, this, [this] {
                if (player->position() <= cues[0].a || (player->hasVideo() && cover->frame.isNull()))
                    return fail("回听或视频解码异常");
                grab().save(smokeDir + "/playing.png");
                QTimer::singleShot(1800, this, [this] {
                    if (cues[0].b - cues[0].a < 2000 && player->playbackState() == QMediaPlayer::PlayingState)
                        return fail("单句自动暂停异常");
                    player->pause();
                    grab().save(smokeDir + "/paused.png");
                    if (!saveTo(smokeDir + "/edited.tingji"))
                        return;
                    doExport(smokeDir + "/test", QJsonArray{"docx", "txt", "srt", "vtt"});
                });
            });
        });
    } else if (!cues.isEmpty()) {
        QTimer::singleShot(1400, this, [this] {
            if (player->duration() <= 0)
                return fail("媒体预览不可用");
            doExport(smokeDir + "/test", QJsonArray{"docx", "txt", "srt", "vtt"});
        });
    } else
        start();
}
void Window::finishTest(QString issue) {
    QFile log(smokeDir + "/result.txt");
    if (log.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        auto msg = issue.isEmpty() ? QString("OK segments=%1 exported=%2 duration=%3")
                                         .arg(cues.size())
                                         .arg(savedFiles.size())
                                         .arg(player->duration())
                                   : "ERROR " + issue + "\n" + QString::fromUtf8(errors);
        log.write(msg.toUtf8());
    }
    changed = false;
    QCoreApplication::exit(issue.isEmpty() ? 0 : 1);
}
