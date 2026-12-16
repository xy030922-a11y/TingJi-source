# 听记 TingJi

Windows x64 的本地录音和视频转写工具。操作方法见 [使用说明](使用说明.txt)。源码包不含媒体、用户工程、模型和二进制依赖。

## 代码入口

| 文件 | 用途 |
| --- | --- |
| main.cpp、window.cpp | Qt 桌面界面、媒体播放、逐句校对、快捷键 |
| design.h、design.cpp | 深浅主题、矢量图形、转写模式切换和音频波形时间轴 |
| tasks.cpp、window.h | 工程读写、进度、取消任务、子进程管理 |
| engine/worker.py | 每项任务的入口，通过 UTF-8 JSON 和桌面端通信 |
| engine/audio.py | FFmpeg 解码、语音检测、声纹分组、音高估算、绿框辅助检查 |
| engine/refine.py | 本机 Qwen3-ASR 复听、差异检查和异常候选过滤 |
| engine/export.py | 生成可编辑 Word、TXT、SRT、VTT |
| engine/assets.py、bundle.py | 下载校验、整理便携运行环境 |

## 从源码构建

使用 Windows x64、Visual Studio 的 C++ 工具与 Windows SDK、CMake 3.22 或更高版本、Ninja、Qt 6 MSVC 版的 Widgets、Multimedia、MultimediaWidgets、Svg。还需要 CPython 3.12 x64、可用的 pip、FFmpeg 共享库发行目录和 Microsoft Visual C++ x64 CRT 目录。首次构建从 Python 官网、GitHub release、PyPI 等获取公开依赖。

在 x64 Developer PowerShell 中切换到解压后的源码目录。根据本机安装位置修改路径。

```powershell
.\build.ps1 -Qt 'C:\Qt\6.12.0\msvc2022_64' -FFmpeg 'C:\SDK\ffmpeg-7.1-full_build-shared' -Crt 'C:\SDK\Microsoft.VC145.CRT' -Python 'C:\Python312\python.exe'
```

FFmpeg 目录中应有 LICENSE 和 bin 子目录，包含 ffmpeg.exe、ffprobe.exe 及配套 DLL。CRT 指定 x64 的 DLL 所在目录。使用空输出目录构建，默认生成 dist\TingJi。加入 -WithQwen 会下载额外两份模型，合计约 2.52 GB。可以复用 cache 目录的已校验压缩文件。运行时通过相对路径读模型。

改 C++ 代码后可单独执行 `cmake --build build`，再把新的 TingJi.exe 放回已经部署的文件夹。改 Python 代码后可更新相应的 engine 文件。更新前先关闭运行中的程序。第三方组件见 [组件说明](第三方组件.txt)。

## 测试

* `python -B -X utf8 tests/test_engine.py` 检查导出、文件保护、术语处理及工程读写，无需下载模型。
* 从已经部署的软件目录执行 `TingJi.exe --smoke "D:\samples\demo.mp4" "D:\samples\test-output" standard`。最后一个参数可改为 fast 或 high。请使用独立的空测试目录。程序调用实际转写和导出流程，保存 test.tingji、四种导出文件和 result.txt。实际用时与设备和媒体有关。
* 以含本地媒体路径的 .tingji 工程替换输入，再将模式设为 ui，可额外测试回听、筛选、文字编辑、标记与另存。
* `python tests/check_export.py "D:\samples\test-output\test.tingji" "D:\samples\test-output\test"` 逐条比较四种格式的内容和字幕时间，用于时间有序、无重叠的工程。

## 处理边界

第一条音轨转换为 16 kHz 单声道。自动分段时尽量避开语音中间，长发言会拆段。重叠发言按单一时间线标记复核，无法从混合音轨无损分离两路音频。说话人分组只对当前文件有效。标签可人工交换，正文可人工编辑。快速和标准模式依停顿添加少量标点，高精度由模型再识别。专有名词和短应答需要回听。

桌面端创建独立临时目录并用 Windows Job Object 管理子进程。高精度使用关闭网页界面的短时本机服务，随机端口和会话密钥，音频请求绕过系统代理。可选的模型下载走 HTTPS，并检查文件大小与 SHA-256。
