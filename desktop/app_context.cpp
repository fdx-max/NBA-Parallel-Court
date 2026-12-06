#include "app_context.h"

#include <QDir>
#include <QtConcurrent/QtConcurrentRun>

#include <exception>
#include <filesystem>
#include <utility>

namespace
{
// 引擎读取的四张表，界面在加载前先检查它们是否齐全。
const char* const dataFiles[] = {"players.csv", "teams.csv", "rosters.csv", "player_shooting.csv"};
}

AppContext::AppContext(QObject* parent) : QObject(parent) {}

QStringList AppContext::missingDataFiles(const QString& directory)
{
    QStringList missing;
    const QDir dir(directory);
    for (const char* name : dataFiles)
    {
        if (!dir.exists(QString::fromLatin1(name))) missing << QString::fromLatin1(name);
    }
    return missing;
}

bool AppContext::loadData(const QString& directory)
{
    dataDirectory_ = directory;
    const QStringList missing = missingDataFiles(directory);
    if (!missing.isEmpty())
    {
        hasData_ = false;
        data_ = nba::GameData{};
        loadError_ = QStringLiteral("数据目录缺少文件：%1").arg(missing.join(QStringLiteral("、")));
        emit dataChanged();
        return false;
    }

    try
    {
        // 用宽字符路径构造，避免中文目录下文件名被系统代码页改写。
        data_ = nba::LoadGameData(std::filesystem::path(directory.toStdWString()));
        hasData_ = true;
        loadError_.clear();
    }
    catch (const std::exception& error)
    {
        hasData_ = false;
        data_ = nba::GameData{};
        loadError_ = QString::fromUtf8(error.what());
    }
    emit dataChanged();
    return hasData_;
}

void AppContext::runTask(const QString& label, std::function<void()> work,
                         std::function<void(const QString&)> finished)
{
    if (busy_)
    {
        emit statusMessage(QStringLiteral("已有模拟任务在运行，请等它结束。"));
        return;
    }

    busy_ = true;
    emit busyChanged(true);
    emit statusMessage(label + QStringLiteral("…"));

    // 错误文字由工作线程写入、界面线程在 finished 之后读取。
    auto error = std::make_shared<QString>();
    watcher_ = new QFutureWatcher<void>(this);
    connect(watcher_, &QFutureWatcherBase::finished, this,
            [this, label, finished, error]() {
                if (watcher_) watcher_->deleteLater();
                watcher_ = nullptr;
                busy_ = false;
                emit busyChanged(false);
                if (error->isEmpty())
                {
                    emit statusMessage(label + QStringLiteral("完成。"));
                }
                else
                {
                    emit statusMessage(label + QStringLiteral("失败：") + *error);
                    emit taskFailed(label, *error);
                }
                if (finished) finished(*error);
            });

    watcher_->setFuture(QtConcurrent::run([work = std::move(work), error]() {
        try
        {
            work();
        }
        catch (const std::exception& failure)
        {
            *error = QString::fromUtf8(failure.what());
        }
        catch (...)
        {
            *error = QStringLiteral("未知的模拟错误");
        }
    }));
}

void AppContext::waitForRunningTask()
{
    if (watcher_) watcher_->waitForFinished();
}
