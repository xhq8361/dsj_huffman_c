#include "common.h"
#include <array>
#include <algorithm>

class TreeView final : public QGraphicsView {
public:
    using QGraphicsView::QGraphicsView;
    void zoom(double factor) {
        double next = transform().m11() * factor;
        if (next >= 0.015 && next <= 5) scale(factor, factor);
    }
protected:
    void wheelEvent(QWheelEvent *event) override {
        zoom(event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15); event->accept();
    }
};
class TreePage final : public TaskPage {
public:
    TreePage() : TaskPage("哈夫曼树", "查看合并结果。滚轮缩放、拖动平移，点击节点查看根路径；左边为 0，右边为 1。") {
        settings = new QWidget;
        auto *form = new QVBoxLayout(settings); form->setContentsMargins(0, 0, 0, 0);
        input_ = new InputPanel; form->addWidget(input_);
        auto *run = new QPushButton("构建并显示"); run->setObjectName("run"); form->addWidget(run, 0, Qt::AlignLeft);
        body->addWidget(settings);
        auto *toolbar = new QHBoxLayout;
        auto *fit = new QPushButton("适应窗口"), *plus = new QPushButton("放大"), *minus = new QPushButton("缩小");
        auto *array = new QPushButton("节点 / 游标表"), *image = new QPushButton("导出 PNG…"), *full = new QPushButton("全屏查看");
        for (auto *button : {fit, plus, minus, array, image, full}) toolbar->addWidget(button);
        toolbar->addStretch(); body->addLayout(toolbar);
        scene_ = new QGraphicsScene(this);
        view_ = new TreeView(scene_); view_->setObjectName("treeView");
        view_->setRenderHint(QPainter::Antialiasing); view_->setDragMode(QGraphicsView::ScrollHandDrag);
        view_->setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
        view_->setMinimumHeight(220); body->addWidget(view_, 1);
        detail_ = new QLabel("尚未构建哈夫曼树。"); detail_->setWordWrap(true); detail_->setObjectName("treeDetail");
        body->addWidget(detail_); body->addWidget(progress); body->addWidget(status);
        connect(run, &QPushButton::clicked, this, [this] { runTask(); });
        connect(fit, &QPushButton::clicked, this, [this] { fitTree(); });
        connect(plus, &QPushButton::clicked, this, [this] { view_->zoom(1.3); });
        connect(minus, &QPushButton::clicked, this, [this] { view_->zoom(1 / 1.3); });
        connect(array, &QPushButton::clicked, this, [this] { showArray(); });
        connect(image, &QPushButton::clicked, this, [this] { exportScene(this, scene_); });
        connect(full, &QPushButton::clicked, this, [this] {
            QDialog dialog(this); dialog.setWindowTitle("哈夫曼树 · Esc 返回");
            auto *layout = new QVBoxLayout(&dialog);
            auto *view = new TreeView(scene_); view->setRenderHint(QPainter::Antialiasing);
            view->setDragMode(QGraphicsView::ScrollHandDrag); layout->addWidget(view);
            dialog.showMaximized(); view->fitInView(scene_->sceneRect(), Qt::KeepAspectRatio); dialog.exec();
        });
        connect(scene_, &QGraphicsScene::selectionChanged, this, [this] { showSelection(); });
        auto invalidate = [this] {
            result_.reset(); scene_->clear(); boxes_.fill(nullptr); edges_.fill(nullptr);
            detail_->setText("输入或算法已改变，请重新构建。");
        };
        connect(input_->path, &QLineEdit::textChanged, this, invalidate);
        connect(input_->queue, &QComboBox::currentIndexChanged, this, invalidate);
        connect(input_->tree, &QComboBox::currentIndexChanged, this, invalidate);
    }
    ~TreePage() override { disconnect(scene_, nullptr, this, nullptr); }
    void setInput(const QString &path) override { if (!busy()) input_->path->setText(path); }
    void runTask() override {
        if (busy()) return;
        QByteArray path = input_->path->text().trimmed().toUtf8();
        if (path.isEmpty()) { report(HUF_E_ARGUMENT); return; }
        QByteArray q = input_->queue->currentText().toUtf8(), t = input_->tree->currentText().toUtf8();
        auto result = std::make_shared<HufAnalysis>();
        launch([path, q, t, result] {
            HufOptions options = {q.constData(), t.constData()};
            return huf_service_analyze(path.constData(), &options, result.get());
        }, [this, result](int rc) {
            report(rc, "构建完成。点击节点可高亮根路径。");
            if (rc) return;
            { QSignalBlocker blocker(scene_); scene_->clear(); }
            boxes_.fill(nullptr); edges_.fill(nullptr); result_ = result;
            if (result->root < 0) {
                scene_->addText("空文件：没有哈夫曼树节点。"); fitTree(); detail_->setText("0 个节点，WPL = 0。"); return;
            }
            double leaf = 0;
            layoutNode(result->root, 0, leaf);
            for (int i = 0; i < result->node_count; ++i) {
                const HufNode &n = result->nodes[i];
                if (n.parent >= 0) {
                    QPointF from = positions_[n.parent] + QPointF(0, 30), to = positions_[i] - QPointF(0, 30);
                    edges_[i] = scene_->addLine(QLineF(from, to), QPen(QColor("#a3b3c9"), 2));
                    auto *label = scene_->addSimpleText(result->nodes[n.parent].left == i ? "0" : "1");
                    label->setPos((from + to) / 2 + QPointF(4, -12)); label->setBrush(QColor("#526882"));
                }
            }
            for (int i = 0; i < result->node_count; ++i) {
                const auto &n = result->nodes[i]; bool isLeaf = n.symbol >= 0;
                auto *box = scene_->addRect(QRectF(positions_[i] - QPointF(54, 29), QSizeF(108, 58)),
                    QPen(QColor("#497b94"), 1.5), QBrush(isLeaf ? QColor("#d8f1e9") : QColor("#e8effa")));
                box->setFlag(QGraphicsItem::ItemIsSelectable); box->setData(0, i); boxes_[i] = box;
                QString text = (isLeaf ? symbolText(n.symbol) : QString("节点 %1").arg(i)) + QString("\n%1").arg(n.frequency);
                auto *label = new QGraphicsSimpleTextItem(text, box);
                label->setPos(positions_[i] - QPointF(label->boundingRect().width() / 2, label->boundingRect().height() / 2));
                label->setAcceptedMouseButtons(Qt::NoButton);
                box->setToolTip(isLeaf ? QString("字节 %1\n编码 %2").arg(n.symbol).arg(result->codes[n.symbol])
                                      : QString("权值 %1").arg(n.frequency));
            }
            scene_->setSceneRect(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 40)); fitTree();
            detail_->setText(QString("%1 个节点 · %2 种字节 · WPL %3 · 建树 %4 ms")
                .arg(result->node_count).arg(result->symbol_count).arg(qulonglong(result->weighted_path_length)).arg(result->tree_ms, 0, 'f', 3));
        });
    }
private:
    void layoutNode(int index, int depth, double &leaf) {
        const auto &n = result_->nodes[index];
        if (n.symbol >= 0) positions_[index] = QPointF(leaf++ * 135, depth * 110);
        else {
            layoutNode(n.left, depth + 1, leaf); layoutNode(n.right, depth + 1, leaf);
            positions_[index] = QPointF((positions_[n.left].x() + positions_[n.right].x()) / 2, depth * 110);
        }
    }
    void fitTree() { view_->fitInView(scene_->itemsBoundingRect().adjusted(-40, -40, 40, 40), Qt::KeepAspectRatio); }
    void showSelection() {
        if (!result_ || !result_->node_count) return;
        for (int i = 0; i < result_->node_count; ++i) {
            if (boxes_[i]) boxes_[i]->setPen(QPen(QColor("#497b94"), 1.5));
            if (edges_[i]) edges_[i]->setPen(QPen(QColor("#a3b3c9"), 2));
        }
        auto selection = scene_->selectedItems();
        if (selection.isEmpty()) return;
        int index = selection.first()->data(0).toInt();
        const auto &n = result_->nodes[index];
        detail_->setText(QString("索引 %1 · 权值 %2 · parent=%3 · left=%4 · right=%5%6")
            .arg(index).arg(n.frequency).arg(n.parent).arg(n.left).arg(n.right)
            .arg(n.symbol >= 0 ? QString(" · %1 · 编码 %2").arg(symbolText(n.symbol), result_->codes[n.symbol]) : QString()));
        while (index >= 0) {
            if (boxes_[index]) boxes_[index]->setPen(QPen(QColor("#e08a24"), 3));
            if (edges_[index]) edges_[index]->setPen(QPen(QColor("#e08a24"), 3));
            index = result_->nodes[index].parent;
        }
    }
    void showArray() {
        if (!result_) return;
        QDialog dialog(this); dialog.setWindowTitle("节点与游标表"); dialog.resize(760, 580);
        auto *layout = new QVBoxLayout(&dialog); auto *table = new QTableWidget;
        configureTable(table, {"索引", "符号", "权值", "parent", "left", "right"});
        table->setSortingEnabled(false); table->setRowCount(result_->node_count);
        for (int i = 0; i < result_->node_count; ++i) {
            const auto &n = result_->nodes[i];
            table->setItem(i, 0, numericItem(i)); table->setItem(i, 1, new QTableWidgetItem(n.symbol < 0 ? "内部节点" : symbolText(n.symbol)));
            table->setItem(i, 2, numericItem(qulonglong(n.frequency))); table->setItem(i, 3, numericItem(n.parent));
            table->setItem(i, 4, numericItem(n.left)); table->setItem(i, 5, numericItem(n.right));
        }
        table->setSortingEnabled(true); layout->addWidget(table); dialog.exec();
    }
    InputPanel *input_;
    TreeView *view_;
    QGraphicsScene *scene_;
    QLabel *detail_;
    std::shared_ptr<HufAnalysis> result_;
    std::array<QPointF, 511> positions_;
    std::array<QGraphicsRectItem *, 511> boxes_{};
    std::array<QGraphicsLineItem *, 511> edges_{};
};
TaskPage *createTreePage() { return new TreePage; }
