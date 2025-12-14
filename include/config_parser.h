#ifndef CONFIG_PARSER_H
#define CONFIG_PARSER_H

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct WebSocketConfig {
    std::string host;
    int port;
    int max_connections;
    size_t message_size_limit;
};

struct HttpConfig {
    std::string host;
    int port;
    std::string static_files_path;
    size_t max_file_size;
};

struct StorageConfig {
    std::string images_directory;
    int max_images;
    int max_width;
    int max_height;
    double downscale_factor;
    std::vector<std::string> allowed_extensions;
};

struct LoggingConfig {
    std::string level;
    std::string file;
    size_t max_file_size;
};

struct ServerConfig {
    WebSocketConfig websocket;
    HttpConfig http;
    StorageConfig storage;
    LoggingConfig logging;
};

class ConfigParser {
public:
    static ServerConfig load_config(const std::string& config_file);
    
private:
    static WebSocketConfig parse_websocket_config(const nlohmann::json& j);
    static HttpConfig parse_http_config(const nlohmann::json& j);
    static StorageConfig parse_storage_config(const nlohmann::json& j);
    static LoggingConfig parse_logging_config(const nlohmann::json& j);
};

#endif // CONFIG_PARSER_H
