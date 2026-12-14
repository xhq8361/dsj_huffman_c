#include "common.h"

class CodecPage final : public TaskPage {
public:
    CodecPage() : TaskPage("编码与解压", "选择一种队列与树存储方式，压缩文件或校验并还原 HUF1 文件。") {
        settings = new QWidget;
        auto *form = new QVBoxLayout(settings); form->setContentsMargins(0, 0, 0, 0);
        input_ = new InputPanel; form->addWidget(input_);
        auto *row = new QHBoxLayout;
        mode_ = new QComboBox; mode_->setObjectName("mode"); mode_->addItems({"编码为 .cod", "解压 .cod"});
        output_ = new QLineEdit; output_->setObjectName("output"); output_->setPlaceholderText("输出文件路径");
        auto *choose = new QPushButton("保存到…");
        row->addWidget(mode_); row->addWidget(output_, 1); row->addWidget(choose); form->addLayout(row);
        auto *run = new QPushButton("开始处理"); run->setObjectName("run"); form->addWidget(run, 0, Qt::AlignLeft);
        body->addWidget(settings);
        stats_ = new QLabel("处理完成后显示文件大小、压缩率、CRC32 和耗时。"); stats_->setObjectName("stats");
        stats_->setWordWrap(true); stats_->setMinimumHeight(84); body->addWidget(stats_);
        log_ = new QPlainTextEdit; log_->setReadOnly(true); log_->setObjectName("log"); body->addWidget(log_, 1);
        body->addWidget(progress); body->addWidget(status);
        connect(run, &QPushButton::clicked, this, [this] { runTask(); });
        connect(input_->path, &QLineEdit::textChanged, this, [this] { suggestOutput(); });
        connect(mode_, &QComboBox::currentIndexChanged, this, [this] { suggestOutput(); });
        connect(choose, &QPushButton::clicked, this, [this] {
            QString file = QFileDialog::getSaveFileName(this, "选择输出文件", output_->text(),
                mode_->currentIndex() ? "所有文件 (*)" : "HUF1 (*.cod)");
            if (!file.isEmpty()) output_->setText(file);
        });
    }
    void setInput(const QString &path) override { if (!busy()) input_->path->setText(path); }
    void runTask() override {
        if (busy()) return;
        const QString source = input_->path->text().trimmed(), target = output_->text().trimmed();
        if (source.isEmpty() || target.isEmpty()) { report(HUF_E_ARGUMENT); return; }
        const QByteArray in = source.toUtf8(), out = target.toUtf8();
        const QByteArray queue = input_->queue->currentText().toUtf8(), tree = input_->tree->currentText().toUtf8();
        bool decode = mode_->currentIndex() == 1;
        auto result = std::make_shared<HufResult>();
        log_->clear(); log_->appendPlainText(QString("%1\n%2 → %3\n%4 / %5")
            .arg(decode ? "正在解压并校验…" : "正在统计、建树与编码…", source, target,
                 QString::fromUtf8(queue), QString::fromUtf8(tree)));
        launch([in, out, queue, tree, decode, result] {
            HufOptions options = {queue.constData(), tree.constData()};
            return decode ? huf_service_decode(in.constData(), out.constData(), &options, result.get())
                          : huf_service_encode(in.constData(), out.constData(), &options, result.get());
        }, [this, result, target, source, decode](int rc) {
            report(rc, "已完成：" + target);
            if (rc) { log_->appendPlainText(QString::fromUtf8(huf_strerror(rc))); return; }
            double ratio = result->original_size ? 100.0 * double(result->compressed_size) / double(result->original_size) : 0;
            QString details = QString("原始 %1 B   ·   COD %2 B   ·   编码数据 %3 B   ·   占原文件 %4%\n"
                "符号 %5   ·   补齐 %6 位   ·   CRC32 %7   ·   建树 %8 ms   ·   总耗时 %9 ms")
                .arg(qulonglong(result->original_size)).arg(qulonglong(result->compressed_size))
                .arg(qulonglong(result->payload_size)).arg(ratio, 0, 'f', 2).arg(result->symbol_count)
                .arg(result->padding).arg(result->crc32, 8, 16, QChar('0'))
                .arg(result->tree_ms, 0, 'f', 3).arg(result->elapsed_ms, 0, 'f', 3);
            stats_->setText(details); log_->appendPlainText(details);
            if (decode) log_->appendPlainText("CRC32 与频率表校验通过。");
            else if (result->compressed_size >= result->original_size) log_->appendPlainText("文件头开销或数据分布使压缩后大小未减少。");
            emit fileReady(decode ? target : source);
        });
    }
private:
    void suggestOutput() {
        QString path = input_->path->text();
        if (path.isEmpty()) return;
        output_->setText(mode_->currentIndex() ? path + ".restored" : path + ".cod");
    }
    InputPanel *input_;
    QComboBox *mode_;
    QLineEdit *output_;
    QLabel *stats_;
    QPlainTextEdit *log_;
};
TaskPage *createCodecPage() { return new CodecPage; }
