#include "common.h"
#include <algorithm>

TaskPage::TaskPage(const QString &title, const QString &description, QWidget *parent) : QWidget(parent) {
    body = new QVBoxLayout(this);
    body->setContentsMargins(28, 24, 28, 20); body->setSpacing(16);
    auto *heading = new QLabel(title); heading->setObjectName("pageTitle");
    auto *subtitle = new QLabel(description); subtitle->setWordWrap(true); subtitle->setObjectName("subtitle");
    body->addWidget(heading); body->addWidget(subtitle);
    status = new QLabel("就绪"); status->setWordWrap(true); status->setObjectName("status");
    progress = new QProgressBar; progress->setObjectName("progress"); progress->setRange(0, 100); progress->setValue(0);
}
TaskPage::~TaskPage() {
    if (job_) { job_->requestInterruption(); job_->wait(); delete job_; }
}
void TaskPage::launch(std::function<int()> action, std::function<void(int)> complete) {
    if (busy()) return;
    lastError_ = HUF_OK;
    if (settings) settings->setEnabled(false);
    status->setText("正在处理…"); status->setStyleSheet("");
    progress->setRange(0, 0);
    job_ = new JobThread(std::move(action));
    auto *job = job_;
    connect(job, &QThread::finished, this, [this, job, complete = std::move(complete)] {
        int rc = job->result; job_ = nullptr; lastError_ = rc;
        job->deleteLater();
        if (settings) settings->setEnabled(true);
        progress->setRange(0, 100); progress->setValue(rc ? 0 : 100);
        complete(rc);
        emit busyChanged(false);
    });
    emit busyChanged(true); job->start();
}
void TaskPage::report(int error, const QString &success) {
    lastError_ = error;
    status->setText(error ? QString::fromUtf8(huf_strerror(error)) + QString("（%1）").arg(error) : success);
    status->setStyleSheet(error ? "color:#b42318" : "color:#176c53");
}
InputPanel::InputPanel(QWidget *parent) : QGroupBox("输入与算法", parent) {
    auto *layout = new QGridLayout(this);
    path = new QLineEdit; path->setPlaceholderText("选择文本、二进制文件或 .cod 文件"); path->setObjectName("input");
    auto *browse = new QPushButton("选择文件…");
    queue = new QComboBox; queue->setObjectName("queue");
    queue->addItems({"heap", "list", "linked", "circular", "doubly", "circular_doubly", "static"});
    tree = new QComboBox; tree->setObjectName("tree"); tree->addItems({"pointer", "array"});
    layout->addWidget(path, 0, 0, 1, 3); layout->addWidget(browse, 0, 3);
    layout->addWidget(new QLabel("优先队列"), 1, 0); layout->addWidget(queue, 1, 1);
    layout->addWidget(new QLabel("树存储"), 1, 2); layout->addWidget(tree, 1, 3);
    layout->setColumnStretch(1, 1);
    connect(browse, &QPushButton::clicked, this, [this] {
        QString file = QFileDialog::getOpenFileName(this, "选择输入文件", path->text(), "所有文件 (*);;HUF1 文件 (*.cod)");
        if (!file.isEmpty()) path->setText(file);
    });
}
QString symbolText(int symbol) {
    switch (symbol) {
    case 0: return "NUL"; case 9: return "TAB"; case 10: return "LF"; case 13: return "CR"; case 32: return "SPACE";
    default:
        if (symbol >= 33 && symbol <= 126) return QString(QChar(symbol));
        return QString("0x%1").arg(symbol, 2, 16, QChar('0')).toUpper();
    }
}
QTableWidgetItem *numericItem(const QVariant &number) {
    auto *item = new QTableWidgetItem; item->setData(Qt::DisplayRole, number); return item;
}
void configureTable(QTableWidget *table, const QStringList &headers) {
    table->setColumnCount(headers.size()); table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true); table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection(true);
    table->setSortingEnabled(true);
}
void exportScene(QWidget *parent, QGraphicsScene *scene) {
    if (scene->items().isEmpty()) return;
    QString file = QFileDialog::getSaveFileName(parent, "导出图像", "huffman.png", "PNG (*.png)");
    if (file.isEmpty()) return;
    QRectF area = scene->itemsBoundingRect().adjusted(-30, -30, 30, 30);
    double scale = std::min(1.0, 8192.0 / std::max(area.width(), area.height()));
    QSize size(qMax(1, int(area.width() * scale)), qMax(1, int(area.height() * scale)));
    QImage image(size, QImage::Format_ARGB32_Premultiplied); image.fill(Qt::white);
    QPainter painter(&image); painter.setRenderHint(QPainter::Antialiasing);
    scene->render(&painter, QRectF(QPointF(0, 0), size), area); painter.end();
    if (!image.save(file)) QMessageBox::warning(parent, "导出失败", "无法写入图像文件。");
}
