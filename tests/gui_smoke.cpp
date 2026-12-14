#include "common.h"
#include <QCryptographicHash>
#include <QTemporaryDir>
#include <iostream>
int main(int argc, char **argv) {
    QApplication app(argc, argv); QApplication::setStyle("Fusion");
    QTemporaryDir temp(QCoreApplication::applicationDirPath() + "/gui-smoke-XXXXXX");
    if (!temp.isValid()) return 1;
    const QString source = temp.path() + "/中文 sample.txt";
    QByteArray original = QString("哈夫曼编码 Huffman 🙂\r\n").toUtf8().repeated(12000);
    QFile file(source);
    if (!file.open(QIODevice::WriteOnly) || file.write(original) != original.size()) return 1;
    file.close();
    QString snapshots = QCoreApplication::applicationDirPath() + "/gui-screenshots";
    QDir().mkpath(snapshots);
    MainWindow window; window.setAttribute(Qt::WA_DontShowOnScreen); window.show();
    int phase = 0, ticks = 0, finished = 0;
    bool started = false;
    TaskPage *active = nullptr;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &app, [&] {
        ++ticks;
        if (ticks > 6000) { std::cerr << "GUI smoke timeout\n"; app.exit(1); return; }
        if (!started) {
            int pageIndex = phase < 2 ? 0 : phase == 2 ? 1 : phase < 5 ? 2 : 3;
            active = window.pages[pageIndex]; window.stack->setCurrentIndex(pageIndex);
            if (phase == 1) {
                active->findChild<QComboBox *>("mode")->setCurrentIndex(1);
                active->setInput(source + ".cod");
            } else active->setInput(source);
            if (phase < 5) {
                active->findChild<QComboBox *>("queue")->setCurrentText(phase == 3 ? "linked" : "circular_doubly");
                active->findChild<QComboBox *>("tree")->setCurrentText(phase == 3 ? "pointer" : "array");
            } else active->findChild<QSpinBox *>("repeat")->setValue(20);
            active->runTask();
            if (!active->busy()) { std::cerr << "Task did not start asynchronously\n"; app.exit(1); return; }
            started = true; return;
        }
        if (active->busy()) return;
        if (active->lastError()) { std::cerr << "Service error: " << active->lastError() << "\n"; app.exit(1); return; }
        if (phase == 1) {
            QFile restored(source + ".cod.restored");
            if (!restored.open(QIODevice::ReadOnly) ||
                QCryptographicHash::hash(restored.readAll(), QCryptographicHash::Sha256) != QCryptographicHash::hash(original, QCryptographicHash::Sha256)) {
                std::cerr << "GUI codec SHA256 mismatch\n"; app.exit(1); return;
            }
        } else if (phase == 2) {
            if (active->findChild<QTableWidget *>("analysisTable")->rowCount() < 8) { app.exit(1); return; }
        } else if (phase == 3 || phase == 4) {
            auto *view = active->findChild<QGraphicsView *>("treeView");
            if (view->scene()->items().size() < 10) { app.exit(1); return; }
            for (auto *item : view->scene()->items()) if (item->flags() & QGraphicsItem::ItemIsSelectable) { item->setSelected(true); break; }
        } else if (phase == 5) {
            if (active->findChild<QTableWidget *>("benchmarkTable")->rowCount() != 84) { app.exit(1); return; }
        }
        if (!window.grab().save(snapshots + QString("/page-%1.png").arg(phase))) { app.exit(1); return; }
        ++finished;
        if (++phase == 6) {
            std::cout << "PASS: GUI encode/decode SHA256, analysis, pointer/array tree, 84-row benchmark; "
                      << ticks << " event loop ticks, " << finished << " worker tasks.\n";
            window.close(); app.exit(0); return;
        }
        started = false;
    });
    timer.start(10);
    return app.exec();
}
