#include "common.h"
#include <atomic>
#include <algorithm>
#include <cmath>

class BenchmarkChart final : public QWidget {
public:
    explicit BenchmarkChart(QWidget *parent = nullptr) : QWidget(parent) { setMinimumHeight(220); }
    HufBenchResult result{};
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing); p.fillRect(rect(), Qt::white);
        p.setPen(QColor("#29465f")); p.drawText(QRect(18, 8, width() - 36, 24), "各组合的平均建树耗时（ms）");
        if (!result.count) { p.drawText(rect(), Qt::AlignCenter, "运行实验后显示折线图"); return; }
        QRectF area(65, 40, qMax(10, width() - 300), qMax(10, height() - 105));
        int maxSymbols = 1;
        double maxMs = 0.000001;
        QStringList series;
        for (int i = 0; i < result.count; ++i) {
            auto &r = result.rows[i]; maxMs = std::max(maxMs, r.mean_ms); maxSymbols = std::max(maxSymbols, r.symbol_count);
            QString name = QString("%1/%2").arg(r.queue, r.tree); if (!series.contains(name)) series << name;
        }
        maxMs *= 1.15;
        for (int tick = 0; tick <= 4; ++tick) {
            double y = area.bottom() - area.height() * tick / 4;
            p.setPen(QColor("#e0e7ee")); p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
            p.setPen(QColor("#526882")); p.drawText(QRectF(0, y - 10, 60, 20), Qt::AlignRight | Qt::AlignVCenter, QString::number(maxMs * tick / 4, 'g', 3));
        }
        for (int s = 0; s < series.size(); ++s) {
            QColor color = QColor::fromHsv((s * 47) % 360, 175, 180);
            p.setPen(color);
            p.drawText(QRect(width() - 220, 42 + s * 16, 210, 18), series[s]);
            QList<QPointF> points;
            for (int i = 0; i < result.count; ++i) {
                const auto &r = result.rows[i];
                if (QString("%1/%2").arg(r.queue, r.tree) == series[s])
                    points << QPointF(area.left() + area.width() * r.symbol_count / maxSymbols,
                                      area.bottom() - area.height() * r.mean_ms / maxMs);
            }
            std::sort(points.begin(), points.end(), [](QPointF a, QPointF b) { return a.x() < b.x(); });
            p.setPen(QPen(color, 1.7)); p.setBrush(color);
            for (int i = 0; i < points.size(); ++i) { if (i) p.drawLine(points[i - 1], points[i]); p.drawEllipse(points[i], 3, 3); }
        }
        p.setPen(QColor("#526882"));
        p.drawText(QRectF(area.left(), area.bottom() + 5, area.width(), 24), Qt::AlignRight, QString("符号数量 → %1").arg(maxSymbols));
        p.drawText(QRect(15, height() - 31, width() - 30, 25), Qt::AlignLeft, "点击表格行可单独查看该队列 / 树组合。");
    }
};
struct BenchProgress {
    QProgressBar *bar;
    std::shared_ptr<std::atomic_bool> cancel;
};
static int benchProgress(int percent, void *opaque) {
    auto *context = static_cast<BenchProgress *>(opaque);
    QMetaObject::invokeMethod(context->bar, [bar = context->bar, percent] { bar->setRange(0, 100); bar->setValue(percent); }, Qt::QueuedConnection);
    return context->cancel->load() ? 1 : 0;
}
class BenchmarkPage final : public TaskPage {
public:
    BenchmarkPage() : TaskPage("性能实验", "使用相同频率表比较七种优先队列与两种树。预热后重复测量，统计建树耗时。") {
        settings = new QWidget;
        auto *form = new QVBoxLayout(settings); form->setContentsMargins(0, 0, 0, 0);
        input_ = new InputPanel; input_->queue->insertItem(0, "all"); input_->queue->setCurrentIndex(0);
        input_->tree->insertItem(0, "all"); input_->tree->setCurrentIndex(0); form->addWidget(input_);
        auto *row = new QHBoxLayout;
        mode_ = new QComboBox; mode_->setObjectName("benchMode"); mode_->addItems({"合成数据：8 / 16 / 32 / 64 / 128 / 256", "使用所选文件"});
        repeat_ = new QSpinBox; repeat_->setObjectName("repeat"); repeat_->setRange(1, 100000); repeat_->setValue(100);
        seed_ = new QSpinBox; seed_->setRange(0, 2147483647); seed_->setValue(42);
        auto *run = new QPushButton("开始实验"); run->setObjectName("run");
        row->addWidget(mode_, 1); row->addWidget(new QLabel("重复")); row->addWidget(repeat_);
        row->addWidget(new QLabel("种子")); row->addWidget(seed_); row->addWidget(run); form->addLayout(row);
        body->addWidget(settings);
        auto *actions = new QHBoxLayout;
        cancelButton_ = new QPushButton("取消"); cancelButton_->setEnabled(false);
        import_ = new QPushButton("导入 CSV…"); export_ = new QPushButton("导出 CSV…"); export_->setEnabled(false);
        auto *image = new QPushButton("导出图表 PNG…"), *showAll = new QPushButton("显示全部组合");
        actions->addWidget(cancelButton_); actions->addWidget(import_); actions->addWidget(export_);
        actions->addWidget(image); actions->addWidget(showAll); actions->addStretch(); body->addLayout(actions);
        auto *splitter = new QSplitter(Qt::Vertical);
        chart_ = new BenchmarkChart; chart_->setObjectName("benchmarkChart"); splitter->addWidget(chart_);
        table_ = new QTableWidget; table_->setObjectName("benchmarkTable");
        configureTable(table_, {"符号数", "队列", "树", "次数", "均值 ms", "中位数 ms", "最小 ms", "最大 ms"});
        splitter->addWidget(table_); body->addWidget(splitter, 1);
        body->addWidget(progress); body->addWidget(status);
        connect(run, &QPushButton::clicked, this, [this] { runTask(); });
        connect(cancelButton_, &QPushButton::clicked, this, [this] { if (cancel_) cancel_->store(true); });
        connect(this, &TaskPage::busyChanged, this, [this](bool busy) {
            cancelButton_->setEnabled(busy); import_->setEnabled(!busy); export_->setEnabled(!busy && result_.count);
        });
        connect(showAll, &QPushButton::clicked, this, [this] { chart_->result = result_; chart_->update(); });
        connect(table_, &QTableWidget::cellClicked, this, [this](int row, int) {
            QString queue = table_->item(row, 1)->text(), tree = table_->item(row, 2)->text();
            chart_->result.count = 0;
            for (int i = 0; i < result_.count; ++i)
                if (queue == result_.rows[i].queue && tree == result_.rows[i].tree)
                    chart_->result.rows[chart_->result.count++] = result_.rows[i];
            chart_->update();
        });
        connect(export_, &QPushButton::clicked, this, [this] {
            QString file = QFileDialog::getSaveFileName(this, "导出性能数据", "benchmark.csv", "CSV (*.csv)");
            if (!file.isEmpty()) report(huf_service_bench_export(file.toUtf8().constData(), &result_), "已导出：" + file);
        });
        connect(import_, &QPushButton::clicked, this, [this] {
            QString file = QFileDialog::getOpenFileName(this, "导入性能数据", {}, "CSV (*.csv)");
            if (file.isEmpty()) return;
            auto result = std::make_shared<HufBenchResult>(); QByteArray path = file.toUtf8();
            launch([path, result] { return huf_service_bench_import(path.constData(), result.get()); },
                   [this, result](int rc) { report(rc, "已导入 CSV。"); if (!rc) { result_ = *result; display(); } });
        });
        connect(image, &QPushButton::clicked, this, [this] {
            QString file = QFileDialog::getSaveFileName(this, "导出性能图表", "benchmark.png", "PNG (*.png)");
            if (!file.isEmpty() && !chart_->grab().save(file)) report(HUF_E_WRITE);
        });
    }
    void setInput(const QString &path) override { if (!busy()) input_->path->setText(path); }
    void runTask() override {
        if (busy()) return;
        bool fileMode = mode_->currentIndex() == 1;
        QByteArray path = input_->path->text().trimmed().toUtf8();
        if (fileMode && path.isEmpty()) { report(HUF_E_ARGUMENT); return; }
        QByteArray q = input_->queue->currentText().toUtf8(), t = input_->tree->currentText().toUtf8();
        int repeat = repeat_->value(); unsigned long seed = static_cast<unsigned long>(seed_->value());
        auto result = std::make_shared<HufBenchResult>();
        cancel_ = std::make_shared<std::atomic_bool>(false); auto cancel = cancel_;
        auto *bar = progress;
        launch([path, fileMode, q, t, repeat, seed, result, cancel, bar] {
            HufBenchOptions options = {fileMode ? path.constData() : nullptr, q.constData(), t.constData(), repeat, seed};
            BenchProgress callback = {bar, cancel};
            return huf_service_bench(&options, result.get(), benchProgress, &callback);
        }, [this, result](int rc) {
            report(rc, QString("完成 %1 组实验；计时不包含读取文件、生成码表和释放树。").arg(result->count));
            if (!rc) { result_ = *result; display(); }
        });
    }
private:
    void display() {
        table_->setSortingEnabled(false); table_->setRowCount(result_.count);
        for (int i = 0; i < result_.count; ++i) {
            const auto &r = result_.rows[i];
            table_->setItem(i, 0, numericItem(r.symbol_count)); table_->setItem(i, 1, new QTableWidgetItem(r.queue));
            table_->setItem(i, 2, new QTableWidgetItem(r.tree)); table_->setItem(i, 3, numericItem(r.repeat));
            table_->setItem(i, 4, numericItem(r.mean_ms)); table_->setItem(i, 5, numericItem(r.median_ms));
            table_->setItem(i, 6, numericItem(r.min_ms)); table_->setItem(i, 7, numericItem(r.max_ms));
        }
        table_->setSortingEnabled(true); table_->resizeColumnsToContents();
        chart_->result = result_; chart_->update(); export_->setEnabled(result_.count > 0);
    }
    InputPanel *input_;
    QComboBox *mode_;
    QSpinBox *repeat_, *seed_;
    QPushButton *cancelButton_, *import_, *export_;
    QTableWidget *table_;
    BenchmarkChart *chart_;
    HufBenchResult result_{};
    std::shared_ptr<std::atomic_bool> cancel_;
};
TaskPage *createBenchmarkPage() { return new BenchmarkPage; }
