#ifndef HUF_UI_COMMON_H
#define HUF_UI_COMMON_H
#include "huf.h"
#include <QtWidgets>
#include <functional>
#include <memory>

class JobThread final : public QThread {
public:
    explicit JobThread(std::function<int()> action) : action_(std::move(action)) {}
    int result = HUF_OK;
protected:
    void run() override {
        try { result = action_(); }
        catch (const std::bad_alloc &) { result = HUF_E_MEMORY; }
        catch (...) { result = HUF_E_ARGUMENT; }
    }
private:
    std::function<int()> action_;
};
class TaskPage : public QWidget {
    Q_OBJECT
public:
    explicit TaskPage(const QString &title, const QString &description, QWidget *parent = nullptr);
    ~TaskPage() override;
    bool busy() const { return job_ != nullptr; }
    virtual void setInput(const QString &) {}
    virtual void runTask() = 0;
    int lastError() const { return lastError_; }
signals:
    void busyChanged(bool busy);
    void fileReady(const QString &path);
protected:
    QVBoxLayout *body;
    QWidget *settings = nullptr;
    QLabel *status;
    QProgressBar *progress;
    void launch(std::function<int()> action, std::function<void(int)> complete);
    void report(int error, const QString &success = QString());
private:
    JobThread *job_ = nullptr;
    int lastError_ = HUF_OK;
};
class InputPanel : public QGroupBox {
public:
    explicit InputPanel(QWidget *parent = nullptr);
    QLineEdit *path;
    QComboBox *queue;
    QComboBox *tree;
};
QString symbolText(int symbol);
QTableWidgetItem *numericItem(const QVariant &number);
void configureTable(QTableWidget *table, const QStringList &headers);
void exportScene(QWidget *parent, QGraphicsScene *scene);
TaskPage *createCodecPage();
TaskPage *createAnalysisPage();
TaskPage *createTreePage();
TaskPage *createBenchmarkPage();

class MainWindow : public QMainWindow {
public:
    MainWindow();
    QList<TaskPage *> pages;
    QStackedWidget *stack;
protected:
    void closeEvent(QCloseEvent *event) override;
};
#endif
