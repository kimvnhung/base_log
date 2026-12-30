#include <base_log.h>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <vector>

#ifdef BASE_LOG_USE_QT
#include <QDebug>
#include <QString>
#include <QDateTime>
#include <QThread>
#else
#include <ctime>
#include <iomanip>
#include <iostream>
#endif

namespace {
std::mutex &sinkMutex() { static std::mutex mutex; return mutex; }
struct SinkEntry { LogSinkId id; LogSink sink; };
std::vector<SinkEntry> &sinks() { static std::vector<SinkEntry> value; return value; }
std::mutex &stateMutex() { static std::mutex mutex; return mutex; }
LogSinkId nextSinkId()
{
    static LogSinkId id = 0;
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    return ++id;
}
std::string &sourceState() { static std::string source = "editor"; return source; }

std::uint64_t nextSequence()
{
    static std::uint64_t sequence = 0;
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    return ++sequence;
}

std::string levelName(const char type)
{
    switch (type) {
    case 'T': return "trace";
    case 'D': return "debug";
    case 'I': return "info";
    case 'W': return "warning";
    case 'E': return "error";
    case 'C': return "critical";
    default: return "unknown";
    }
}

void dispatchRecord(const LogRecord &record)
{
    std::vector<LogSink> copy;
    {
        std::lock_guard lock(sinkMutex());
        copy.reserve(sinks().size());
        for (const auto &entry : sinks())
            copy.push_back(entry.sink);
    }
    for (const auto &sink : copy) {
        try { sink(record); } catch (...) { /* logging must not break producers */ }
    }
}

void printRecord(const LogRecord &record, const char levelType)
{
#ifdef BASE_LOG_USE_QT
    const QString formattedMessage = QString("[%1] [%2] [%3] [%4]: %5")
        .arg(QDateTime::fromMSecsSinceEpoch(record.timestamp_ms).toString("yyyy-MM-dd HH:mm:ss.zzz"))
        .arg(QString::number(reinterpret_cast<quintptr>(QThread::currentThreadId()), 16))
        .arg(levelType)
        .arg(QString::fromStdString(record.context), QString::fromStdString(record.message));
    switch (levelType) {
    case 'T': case 'D': qDebug().noquote() << formattedMessage; break;
    case 'I': qInfo().noquote() << formattedMessage; break;
    case 'W': qWarning().noquote() << formattedMessage; break;
    case 'E': case 'C': qCritical().noquote() << formattedMessage; break;
    default: qDebug().noquote() << formattedMessage; break;
    }
#else
    const auto tt = std::chrono::system_clock::to_time_t(
        std::chrono::system_clock::now());
    std::tm tm = *std::localtime(&tt);
    std::cout << "[" << std::put_time(&tm, "%Y-%m-%d %H:%M:%S") << ":"
              << std::setfill('0') << std::setw(3) << (record.timestamp_ms % 1000) << "] "
              << "[" << levelType << "] [" << record.context << "]: "
              << record.message << std::endl;
#endif
}
}

LogSinkId log_add_sink(LogSink sink)
{
    if (!sink) return 0;
    const LogSinkId id = nextSinkId();
    std::lock_guard lock(sinkMutex());
    sinks().push_back({id, std::move(sink)});
    return id;
}

void log_remove_sink(LogSinkId id)
{
    if (!id) return;
    std::lock_guard lock(sinkMutex());
    auto &registered = sinks();
    registered.erase(std::remove_if(registered.begin(), registered.end(),
                                    [id](const SinkEntry &entry) { return entry.id == id; }),
                     registered.end());
}

void log_remove_all_sinks()
{
    std::lock_guard lock(sinkMutex());
    sinks().clear();
}

void log_set_source(const std::string &source)
{
    std::lock_guard lock(stateMutex());
    sourceState() = source.empty() ? "editor" : source;
}

std::string log_source()
{
    std::lock_guard lock(stateMutex());
    return sourceState();
}

void log_emit_record(LogRecord record)
{
    if (record.sequence == 0)
        record.sequence = nextSequence();
    if (record.timestamp_ms == 0) {
        record.timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
    if (record.source.empty())
        record.source = log_source();
    if (record.code.empty())
        record.code = record.context;
    if (record.context.empty())
        record.context = record.code;

    const char levelType = record.level == "critical" ? 'C'
        : record.level == "error" ? 'E'
        : record.level == "warning" ? 'W'
        : record.level == "info" ? 'I'
        : record.level == "debug" ? 'D' : 'T';
    dispatchRecord(record);
    printRecord(record, levelType);
}

void log_dispatch(const char* type, const char* tag, const std::string& message)
{
    const auto now = std::chrono::system_clock::now();
    const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        now.time_since_epoch()).count();
    const char levelType = (type && type[0]) ? type[0] : '?';
    const std::string tagValue = tag ? tag : "";

    LogRecord record;
    record.sequence = nextSequence();
    record.timestamp_ms = timestamp;
    record.level = levelName(levelType);
    record.source = log_source();
    record.code = tagValue;
    record.context = tagValue;
    record.message = message;

    dispatchRecord(record);
    printRecord(record, levelType);
}
