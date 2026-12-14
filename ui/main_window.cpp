#include "common.h"
MainWindow::MainWindow() {
    setWindowTitle("Huffman Studio · C + Qt"); resize(1200, 850); setMinimumSize(960, 700);
    auto *root = new QWidget; auto *layout = new QHBoxLayout(root); layout->setContentsMargins(0, 0, 0, 0); layout->setSpacing(0);
    auto *sidebar = new QWidget; sidebar->setObjectName("sidebar"); sidebar->setFixedWidth(195);
    auto *nav = new QVBoxLayout(sidebar); nav->setContentsMargins(18, 30, 18, 24); nav->setSpacing(12);
    auto *brand = new QLabel("HUFFMAN\nSTUDIO"); brand->setObjectName("brand"); nav->addWidget(brand);
    auto *caption = new QLabel("数据结构 · 编码实验"); nav->addWidget(caption); nav->addSpacing(24);
    stack = new QStackedWidget; stack->setObjectName("pages");
    pages = {createCodecPage(), createAnalysisPage(), createTreePage(), createBenchmarkPage()};
    QStringList labels = {"01   编码与解压", "02   频率与码表", "03   哈夫曼树", "04   性能实验"};
    auto *buttons = new QButtonGroup(this); buttons->setExclusive(true);
    for (int i = 0; i < pages.size(); ++i) {
        stack->addWidget(pages[i]);
        auto *button = new QPushButton(labels[i]); button->setCheckable(true); button->setObjectName("navButton");
        buttons->addButton(button, i); nav->addWidget(button); if (!i) button->setChecked(true);
        connect(button, &QPushButton::clicked, this, [this, i] { stack->setCurrentIndex(i); });
        connect(pages[i], &TaskPage::busyChanged, this, [this] {
            bool busy = false; for (auto *page : pages) busy |= page->busy();
            statusBar()->showMessage(busy ? "后台任务运行中，完成后可关闭窗口。" : "就绪");
        });
    }
    connect(stack, &QStackedWidget::currentChanged, this, [buttons](int index) { if (auto *button = buttons->button(index)) button->setChecked(true); });
    nav->addStretch(); auto *footer = new QLabel("HUF1 · 7 种队列\n2 种树存储"); nav->addWidget(footer);
    layout->addWidget(sidebar); layout->addWidget(stack, 1); setCentralWidget(root);
    connect(pages[0], &TaskPage::fileReady, this, [this](const QString &path) {
        for (int i = 1; i < pages.size(); ++i) pages[i]->setInput(path);
    });
    statusBar()->showMessage("就绪");
    setStyleSheet(R"(
        QMainWindow, QWidget { font-family: "Microsoft YaHei UI"; font-size: 13px; color: #21364a; }
        QMainWindow, QStackedWidget { background: #f4f7fb; }
        QWidget#sidebar { background: #142638; }
        QWidget#sidebar QLabel { color: #b5c9dc; background: transparent; }
        QLabel#brand { color: white; font-size: 24px; font-weight: 700; }
        QLabel#pageTitle { font-size: 25px; font-weight: 700; color: #16344d; }
        QLabel#subtitle { color: #62788e; }
        QPushButton { background: #e5edf5; border: 1px solid #c9d6e3; border-radius: 6px; padding: 8px 12px; }
        QPushButton:hover { background: #d5e4f1; }
        QPushButton:disabled { color: #95a4b4; background: #edf1f5; }
        QPushButton#run { background: #166a81; color: white; border: none; padding: 10px 22px; }
        QPushButton#run:disabled { background: #8fb6bf; }
        QPushButton#navButton { color: #d3e0ed; background: transparent; border: none; text-align: left; padding: 12px 8px; }
        QPushButton#navButton:checked { color: white; background: #28506d; }
        QGroupBox { border: 1px solid #d6e0eb; border-radius: 8px; margin-top: 12px; padding: 16px 10px 10px; background: white; }
        QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 5px; }
        QLineEdit, QComboBox, QSpinBox { background: white; border: 1px solid #c9d6e3; border-radius: 5px; padding: 6px; }
        QTableWidget, QPlainTextEdit, QGraphicsView { background: white; border: 1px solid #d6e0eb; border-radius: 6px; }
        QHeaderView::section { background: #e9f0f7; border: none; padding: 7px; }
        QProgressBar { border: none; background: #e4edf4; border-radius: 4px; text-align: center; max-height: 15px; }
        QProgressBar::chunk { background: #299a8f; border-radius: 4px; }
    )");
}
void MainWindow::closeEvent(QCloseEvent *event) {
    for (auto *page : pages) if (page->busy()) {
        statusBar()->showMessage("请等待后台任务完成；性能实验可以先取消。"); event->ignore(); return;
    }
    QMainWindow::closeEvent(event);
}
