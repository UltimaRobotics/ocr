#ifndef LOGGER_H
#define LOGGER_H

#include <string>
#include <fstream>
#include <mutex>
#include <memory>

enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR
};

class Logger {
private:
    std::ofstream log_file;
    std::mutex log_mutex;
    LogLevel current_level;
    std::string filename;
    size_t max_file_size;
    
    void rotate_log_file();
    std::string level_to_string(LogLevel level);
    std::string get_timestamp();
    
public:
    Logger(const std::string& filename, LogLevel level = LogLevel::INFO, size_t max_size = 1024 * 1024);
    ~Logger();
    
    void log(LogLevel level, const std::string& message);
    void debug(const std::string& message);
    void info(const std::string& message);
    void warning(const std::string& message);
    void error(const std::string& message);
    
    void set_level(LogLevel level);
};

extern std::unique_ptr<Logger> g_logger;

#define LOG_DEBUG(msg) if(g_logger) g_logger->debug(msg)
#define LOG_INFO(msg) if(g_logger) g_logger->info(msg)
#define LOG_WARNING(msg) if(g_logger) g_logger->warning(msg)
#define LOG_ERROR(msg) if(g_logger) g_logger->error(msg)

#endif // LOGGER_H
