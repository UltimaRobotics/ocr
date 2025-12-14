#include "config_parser.h"
#include <fstream>
#include <stdexcept>

ServerConfig ConfigParser::load_config(const std::string& config_file) {
    std::ifstream file(config_file);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open config file: " + config_file);
    }
    
    nlohmann::json j;
    try {
        file >> j;
    } catch (const nlohmann::json::parse_error& e) {
        throw std::runtime_error("JSON parse error: " + std::string(e.what()));
    }
    
    ServerConfig config;
    
    try {
        config.websocket = parse_websocket_config(j["websocket"]);
        config.http = parse_http_config(j["http"]);
        config.storage = parse_storage_config(j["storage"]);
        config.logging = parse_logging_config(j["logging"]);
    } catch (const nlohmann::json::out_of_range& e) {
        throw std::runtime_error("Missing required config section: " + std::string(e.what()));
    }
    
    return config;
}

WebSocketConfig ConfigParser::parse_websocket_config(const nlohmann::json& j) {
    WebSocketConfig config;
    config.host = j.value("host", "localhost");
    config.port = j.value("port", 9000);
    config.max_connections = j.value("max_connections", 10);
    config.message_size_limit = j.value("message_size_limit", 10485760);
    return config;
}

HttpConfig ConfigParser::parse_http_config(const nlohmann::json& j) {
    HttpConfig config;
    config.host = j.value("host", "localhost");
    config.port = j.value("port", 8080);
    config.static_files_path = j.value("static_files_path", "./images");
    config.max_file_size = j.value("max_file_size", 10485760);
    return config;
}

StorageConfig ConfigParser::parse_storage_config(const nlohmann::json& j) {
    StorageConfig config;
    config.images_directory = j.value("images_directory", "./images");
    config.max_images = j.value("max_images", 1000);
    config.max_width = j.value("max_width", 1920);
    config.max_height = j.value("max_height", 1080);
    config.downscale_factor = j.value("downscale_factor", 0.75);
    config.allowed_extensions = j.value("allowed_extensions", std::vector<std::string>{"jpg", "jpeg", "png", "gif", "bmp"});
    return config;
}

LoggingConfig ConfigParser::parse_logging_config(const nlohmann::json& j) {
    LoggingConfig config;
    config.level = j.value("level", "info");
    config.file = j.value("file", "./server.log");
    config.max_file_size = j.value("max_file_size", 1048576);
    return config;
}
