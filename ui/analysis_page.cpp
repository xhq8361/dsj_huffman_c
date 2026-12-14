#include "common.h"
#include <cstring>

class AnalysisPage final : public TaskPage {
public:
    AnalysisPage() : TaskPage("频率与编码分析", "按字节查看频率、概率和码表，比较信息熵、平均码长与带权路径长度。") {
        settings = new QWidget;
        auto *form = new QVBoxLayout(settings); form->setContentsMargins(0, 0, 0, 0);
        input_ = new InputPanel; form->addWidget(input_);
        auto *run = new QPushButton("分析文件"); run->setObjectName("run"); form->addWidget(run, 0, Qt::AlignLeft);
        body->addWidget(settings);
        summary_ = new QLabel("选择文件后开始分析。"); summary_->setWordWrap(true); summary_->setObjectName("stats"); body->addWidget(summary_);
        auto *toolbar = new QHBoxLayout;
        filter_ = new QLineEdit; filter_->setPlaceholderText("筛选符号、十六进制值或编码");
        export_ = new QPushButton("导出 CSV…"); export_->setEnabled(false);
        toolbar->addWidget(filter_, 1); toolbar->addWidget(export_); body->addLayout(toolbar);
        table_ = new QTableWidget; table_->setObjectName("analysisTable");
        configureTable(table_, {"字节", "符号", "频率", "概率", "编码", "码长"});
        body->addWidget(table_, 1); body->addWidget(progress); body->addWidget(status);
        connect(run, &QPushButton::clicked, this, [this] { runTask(); });
        connect(filter_, &QLineEdit::textChanged, this, [this] { filterRows(); });
        connect(export_, &QPushButton::clicked, this, [this] {
            if (!result_) return;
            QString path = QFileDialog::getSaveFileName(this, "导出码表", "analysis.csv", "CSV (*.csv)");
            if (!path.isEmpty()) report(huf_service_analysis_export(path.toUtf8().constData(), result_.get()), "已导出：" + path);
        });
        auto invalidate = [this] {
            result_.reset(); table_->setRowCount(0); export_->setEnabled(false);
            summary_->setText("输入或算法已改变，请重新分析。");
        };
        connect(input_->path, &QLineEdit::textChanged, this, invalidate);
        connect(input_->queue, &QComboBox::currentIndexChanged, this, invalidate);
        connect(input_->tree, &QComboBox::currentIndexChanged, this, invalidate);
    }
    void setInput(const QString &path) override { if (!busy()) input_->path->setText(path); }
    void runTask() override {
        if (busy()) return;
        QByteArray path = input_->path->text().trimmed().toUtf8();
        if (path.isEmpty()) { report(HUF_E_ARGUMENT); return; }
        QByteArray q = input_->queue->currentText().toUtf8(), t = input_->tree->currentText().toUtf8();
        auto result = std::make_shared<HufAnalysis>(); export_->setEnabled(false);
        launch([path, q, t, result] {
            HufOptions options = {q.constData(), t.constData()};
            return huf_service_analyze(path.constData(), &options, result.get());
        }, [this, result](int rc) {
            report(rc, "分析完成。UTF-8 文本按原始字节统计。");
            if (rc) return;
            result_ = result; export_->setEnabled(true);
            summary_->setText(QString("总字节 %1   ·   符号 %2   ·   熵 %3 bit   ·   平均码长 %4 bit\n"
                "效率 %5%   ·   WPL %6   ·   编码位数 %7   ·   建树 %8 ms")
                .arg(qulonglong(result->original_size)).arg(result->symbol_count).arg(result->entropy, 0, 'f', 4)
                .arg(result->average_length, 0, 'f', 4).arg(result->efficiency, 0, 'f', 2)
                .arg(qulonglong(result->weighted_path_length)).arg(qulonglong(result->encoded_bits)).arg(result->tree_ms, 0, 'f', 3));
            table_->setSortingEnabled(false); table_->setRowCount(result->symbol_count);
            int row = 0;
            for (int i = 0; i < 256; ++i) if (result->frequencies[i]) {
                table_->setItem(row, 0, numericItem(i)); table_->setItem(row, 1, new QTableWidgetItem(symbolText(i)));
                table_->setItem(row, 2, numericItem(qulonglong(result->frequencies[i])));
                table_->setItem(row, 3, numericItem(double(result->frequencies[i]) / double(result->original_size)));
                table_->setItem(row, 4, new QTableWidgetItem(QString::fromLatin1(result->codes[i])));
                table_->setItem(row, 5, numericItem(int(std::strlen(result->codes[i])))); ++row;
            }
            table_->setSortingEnabled(true); table_->sortItems(2, Qt::DescendingOrder);
            table_->resizeColumnsToContents(); filterRows();
        });
    }
private:
    void filterRows() {
        QString value = filter_->text();
        for (int r = 0; r < table_->rowCount(); ++r) {
            bool visible = value.isEmpty();
            for (int c = 0; c < table_->columnCount(); ++c)
                if (table_->item(r, c) && table_->item(r, c)->text().contains(value, Qt::CaseInsensitive)) visible = true;
            table_->setRowHidden(r, !visible);
        }
    }
    InputPanel *input_;
    QLineEdit *filter_;
    QTableWidget *table_;
    QPushButton *export_;
    QLabel *summary_;
    std::shared_ptr<HufAnalysis> result_;
};
TaskPage *createAnalysisPage() { return new AnalysisPage; }
