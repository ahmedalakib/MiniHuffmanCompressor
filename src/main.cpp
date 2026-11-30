#include "ui/MainWindow.h"

#include <QApplication>
#include <QFile>
#include <QIcon>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName("Mini Huffman Compressor");
    app.setOrganizationName("MiniHuffmanDSA");
    app.setApplicationVersion("1.0.0");
    app.setWindowIcon(QIcon(":/icons/app_icon.png"));

    QFile qssFile(":/styles/dark_theme.qss");
    if (qssFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qssFile.readAll()));
    }

    minihuff::ui::MainWindow window;
    window.show();
    return app.exec();
}
