#pragma once

#include "game_api.h"

#include <QFutureWatcher>
#include <QObject>
#include <QString>

#include <functional>

// 应用级共享状态：一份已加载的联盟数据，加一个串行的耗时任务队列。
// 引擎调用只发生在工作线程，界面线程在任务结束后才读取结果或快照，
// 因此耗时模拟期间窗口仍可操作，也不会出现两个线程同时读写同一份数据。
class AppContext : public QObject
{
    Q_OBJECT

public:
    explicit AppContext(QObject* parent = nullptr);

    // 从指定目录加载四张 CSV。失败时记录原因并返回 false。
    bool loadData(const QString& directory);
    bool hasData() const { return hasData_; }
    const QString& dataDirectory() const { return dataDirectory_; }
    const QString& loadError() const { return loadError_; }
    nba::GameData& data() { return data_; }
    const nba::GameData& data() const { return data_; }
    // 球员编辑等界面直接改动了数据时调用，让其他页面刷新。
    void notifyDataEdited() { emit dataChanged(); }

    // 目录下缺失的 CSV 文件名，供界面给出更具体的提示。
    static QStringList missingDataFiles(const QString& directory);

    bool busy() const { return busy_; }
    // work 在工作线程执行，异常会被转成错误文字交给 finished。
    void runTask(const QString& label, std::function<void()> work,
                 std::function<void(const QString& error)> finished);
    // 关闭窗口时等待仍在运行的任务结束。
    void waitForRunningTask();

signals:
    void busyChanged(bool busy);
    void dataChanged();
    void statusMessage(const QString& message);
    void taskFailed(const QString& label, const QString& error);

private:
    nba::GameData data_;
    QString dataDirectory_;
    QString loadError_;
    bool hasData_ = false;
    bool busy_ = false;
    QFutureWatcher<void>* watcher_ = nullptr;
};
