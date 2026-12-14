#include "common.h"
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Huffman Studio");
    QApplication::setStyle("Fusion");
    MainWindow window; window.show();
    return app.exec();
}

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <vector>
// This Qt binary's EntryPoint library imports an argc symbol absent in GCC 16 UCRT.
// Supply the Windows entry point ourselves, keeping Unicode command-line arguments.
extern "C" int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    int argc = 0;
    wchar_t **wide = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!wide) return 1;
    std::vector<QByteArray> arguments;
    arguments.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) arguments.push_back(QString::fromWCharArray(wide[i]).toUtf8());
    LocalFree(wide);
    std::vector<char *> argv;
    for (auto &argument : arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);
    return main(argc, argv.data());
}
#endif