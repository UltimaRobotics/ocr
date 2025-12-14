#include "config_parser.h"
#include "logger.h"
#include "websocket_server.h"
#include "http_server.h"
#include "image_processor.h"
#include <boost/asio/signal_set.hpp>
#include <iostream>
#include <csignal>
#include <thread>

LogLevel string_to_log_level(const std::string& level) {
    if (level == "debug") return LogLevel::DEBUG;
    if (level == "info") return LogLevel::INFO;
    if (level == "warning") return LogLevel::WARNING;
    if (level == "error") return LogLevel::ERROR;
    return LogLevel::INFO;
}

int main(int argc, char* argv[]) {
    try {
        std::string config_file = "config.json";
        if (argc > 1) {
            config_file = argv[1];
        }
        
        ServerConfig config = ConfigParser::load_config(config_file);
        
        g_logger = std::make_unique<Logger>(
            config.logging.file,
            string_to_log_level(config.logging.level),
            config.logging.max_file_size
        );
        
        LOG_INFO("Starting OCR Engine Server...");
        LOG_INFO("Configuration loaded from: " + config_file);
        
        auto image_processor = std::make_shared<ImageProcessor>(
            config.storage.images_directory,
            config.storage.allowed_extensions,
            config.storage.max_images,
            config.storage.max_width,
            config.storage.max_height,
            config.storage.downscale_factor
        );
        
        // List all available images at startup (before servers start to avoid logger deadlock)
        std::vector<ImageInfo> available_images = image_processor->list_available_images();
        if (available_images.empty()) {
            LOG_INFO("No images found in storage directory");
        } else {
            LOG_INFO("Found " + std::to_string(available_images.size()) + " images in storage:");
            for (const auto& image : available_images) {
                std::string resize_info = image.was_resized ? 
                    " (resized from " + std::to_string(image.original_width) + "x" + std::to_string(image.original_height) + 
                    " to " + std::to_string(image.final_width) + "x" + std::to_string(image.final_height) + ")" : 
                    " (original size " + std::to_string(image.final_width) + "x" + std::to_string(image.final_height) + ")";
                
                LOG_INFO("  - " + image.filename + " (ID: " + image.path_id + ")" + resize_info);
                LOG_INFO("    Download links: http://" + config.http.host + ":" + std::to_string(config.http.port) + 
                         "/img/" + image.path_id + " | http://" + config.http.host + ":" + std::to_string(config.http.port) + 
                         "/download/" + image.filename);
            }
        }
        
        const int threads = std::thread::hardware_concurrency();
        net::io_context ioc(threads);
        
        WebSocketServer ws_server(ioc, config.websocket, image_processor);
        HttpServer http_server(ioc, config.http, image_processor);
        
        ws_server.run();
        http_server.run();
        
        LOG_INFO("Servers started on " + std::to_string(threads) + " threads");
        LOG_INFO("WebSocket server: " + config.websocket.host + ":" + std::to_string(config.websocket.port));
        LOG_INFO("HTTP server: " + config.http.host + ":" + std::to_string(config.http.port));
        
        boost::asio::signal_set signals(ioc, SIGINT, SIGTERM);
        signals.async_wait([&](const boost::system::error_code&, int) {
            LOG_INFO("Shutdown signal received, stopping servers...");
            ioc.stop();
        });
        
        std::vector<std::thread> thread_pool;
        thread_pool.reserve(threads - 1);
        
        for (auto i = 0; i < threads - 1; ++i) {
            thread_pool.emplace_back([&ioc] {
                ioc.run();
            });
        }
        
        ioc.run();
        
        for (auto& thread : thread_pool) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        LOG_INFO("OCR Engine Server stopped");
        
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << std::endl;
        if (g_logger) {
            LOG_ERROR("Fatal error: " + std::string(e.what()));
        }
        return 1;
    }
    
    return 0;
}
