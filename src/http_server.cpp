#include "http_server.h"
#include "logger.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sstream>

HttpSession::HttpSession(tcp::socket&& socket, std::shared_ptr<ImageProcessor> processor, const std::string& static_path)
    : stream_(std::move(socket)), image_processor_(processor), static_files_path_(static_path) {
}

void HttpSession::start() {
    read_request();
}

void HttpSession::read_request() {
    http::async_read(stream_, buffer_, req_,
        beast::bind_front_handler(
            &HttpSession::process_request,
            shared_from_this()));
}

void HttpSession::process_request(beast::error_code ec, std::size_t bytes_transferred) {
    boost::ignore_unused(bytes_transferred);
    
    if (ec) {
        LOG_ERROR("HTTP read error: " + ec.message());
        return;
    }
    auto response = http::response<http::string_body>{http::status::bad_request, req_.version()};
    response.set(http::field::server, "OCR Engine HTTP Server");
    response.set(http::field::content_type, "application/json");
    response.keep_alive(req_.keep_alive());
    
    try {
        std::string target = req_.target().to_string();
        
        if (req_.method() == http::verb::get) {
            if (target == "/") {
                response.result(http::status::ok);
                response.body() = R"({"message": "OCR Engine HTTP Server", "endpoints": ["/list", "/download/{filename}", "/img/{path_id}"]})";
            } else if (target == "/list") {
                handle_list_images();
                return;
            } else if (target.find("/download/") == 0) {
                std::string filename = target.substr(10);
                handle_file_request(filename);
                return;
            } else if (target.find("/img/") == 0) {
                std::string path_id = target.substr(5);
                handle_image_by_id(path_id);
                return;
            } else {
                response.result(http::status::not_found);
                response.body() = R"({"error": "Endpoint not found"})";
            }
        } else if (req_.method() == http::verb::delete_) {
            if (target.find("/img/") == 0) {
                std::string path_id = target.substr(5);
                handle_delete_image(path_id);
                return;
            } else {
                response.result(http::status::method_not_allowed);
                response.body() = R"({"error": "Method not allowed"})";
            }
        } else {
            response.result(http::status::method_not_allowed);
            response.body() = R"({"error": "Method not allowed"})";
        }
    } catch (const std::exception& e) {
        response.result(http::status::internal_server_error);
        response.body() = R"({"error": "Internal server error"})";
        LOG_ERROR("HTTP request processing error: " + std::string(e.what()));
    }
    
    response.prepare_payload();
    send_response(response);
}

void HttpSession::send_response(http::response<http::string_body> response) {
    auto sp = std::make_shared<http::response<http::string_body>>(std::move(response));
    
    http::async_write(stream_, *sp,
        [self = shared_from_this(), sp](beast::error_code ec, std::size_t bytes) {
            boost::ignore_unused(bytes);
            if (ec) {
                LOG_ERROR("HTTP write error: " + ec.message());
            }
        });
}

void HttpSession::handle_image_by_id(const std::string& path_id) {
    try {
        if (!image_processor_->image_exists_by_id(path_id)) {
            auto response = http::response<http::string_body>{http::status::not_found, req_.version()};
            response.set(http::field::server, "OCR Engine HTTP Server");
            response.set(http::field::content_type, "application/json");
            response.keep_alive(req_.keep_alive());
            response.body() = R"({"error": "Image not found"})";
            response.prepare_payload();
            send_response(response);
            return;
        }
        
        std::string file_path = image_processor_->get_image_path_by_id(path_id);
        ImageInfo image_info = image_processor_->get_image_info(path_id);
        std::ifstream file(file_path, std::ios::binary);
        
        if (!file.is_open()) {
            auto response = http::response<http::string_body>{http::status::internal_server_error, req_.version()};
            response.set(http::field::server, "OCR Engine HTTP Server");
            response.set(http::field::content_type, "application/json");
            response.keep_alive(req_.keep_alive());
            response.body() = R"({"error": "Failed to open image file"})";
            response.prepare_payload();
            send_response(response);
            return;
        }
        
        std::ostringstream buffer;
        buffer << file.rdbuf();
        std::string file_content = buffer.str();
        
        std::string content_type = "application/octet-stream";
        if (image_info.filename.find(".jpg") != std::string::npos || image_info.filename.find(".jpeg") != std::string::npos) {
            content_type = "image/jpeg";
        } else if (image_info.filename.find(".png") != std::string::npos) {
            content_type = "image/png";
        } else if (image_info.filename.find(".gif") != std::string::npos) {
            content_type = "image/gif";
        } else if (image_info.filename.find(".bmp") != std::string::npos) {
            content_type = "image/bmp";
        }
        
        auto response = http::response<http::string_body>{http::status::ok, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, content_type);
        response.set(http::field::content_disposition, "inline; filename=\"" + image_info.filename + "\"");
        response.keep_alive(req_.keep_alive());
        response.body() = file_content;
        response.prepare_payload();
        send_response(response);
        
        LOG_INFO("Image accessed by ID: " + path_id + " (" + image_info.filename + ")");
        
    } catch (const std::exception& e) {
        auto response = http::response<http::string_body>{http::status::internal_server_error, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = R"({"error": "Failed to retrieve image"})";
        response.prepare_payload();
        send_response(response);
        
        LOG_ERROR("Failed to retrieve image by ID " + path_id + ": " + std::string(e.what()));
    }
}

void HttpSession::handle_delete_image(const std::string& path_id) {
    try {
        if (image_processor_->delete_image(path_id)) {
            auto response = http::response<http::string_body>{http::status::ok, req_.version()};
            response.set(http::field::server, "OCR Engine HTTP Server");
            response.set(http::field::content_type, "application/json");
            response.keep_alive(req_.keep_alive());
            response.body() = R"({"message": "Image deleted successfully"})";
            response.prepare_payload();
            send_response(response);
            
            LOG_INFO("Image deleted: " + path_id);
        } else {
            auto response = http::response<http::string_body>{http::status::not_found, req_.version()};
            response.set(http::field::server, "OCR Engine HTTP Server");
            response.set(http::field::content_type, "application/json");
            response.keep_alive(req_.keep_alive());
            response.body() = R"({"error": "Image not found"})";
            response.prepare_payload();
            send_response(response);
        }
    } catch (const std::exception& e) {
        auto response = http::response<http::string_body>{http::status::internal_server_error, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = R"({"error": "Failed to delete image"})";
        response.prepare_payload();
        send_response(response);
        
        LOG_ERROR("Failed to delete image " + path_id + ": " + std::string(e.what()));
    }
}

void HttpSession::handle_file_request(const std::string& filename) {
    if (!image_processor_->image_exists_by_filename(filename)) {
        auto response = http::response<http::string_body>{http::status::not_found, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = R"({"error": "File not found"})";
        response.prepare_payload();
        send_response(response);
        return;
    }
    
    std::string file_path = image_processor_->get_image_path_by_filename(filename);
    std::ifstream file(file_path, std::ios::binary);
    
    if (!file.is_open()) {
        auto response = http::response<http::string_body>{http::status::internal_server_error, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = R"({"error": "Failed to open file"})";
        response.prepare_payload();
        send_response(response);
        return;
    }
    
    std::ostringstream buffer;
    buffer << file.rdbuf();
    std::string file_content = buffer.str();
    
    std::string content_type = "application/octet-stream";
    if (filename.find(".jpg") != std::string::npos || filename.find(".jpeg") != std::string::npos) {
        content_type = "image/jpeg";
    } else if (filename.find(".png") != std::string::npos) {
        content_type = "image/png";
    } else if (filename.find(".gif") != std::string::npos) {
        content_type = "image/gif";
    } else if (filename.find(".bmp") != std::string::npos) {
        content_type = "image/bmp";
    }
    
    auto response = http::response<http::string_body>{http::status::ok, req_.version()};
    response.set(http::field::server, "OCR Engine HTTP Server");
    response.set(http::field::content_type, content_type);
    response.set(http::field::content_disposition, "attachment; filename=\"" + filename + "\"");
    response.keep_alive(req_.keep_alive());
    response.body() = file_content;
    response.prepare_payload();
    send_response(response);
    
    LOG_INFO("File downloaded: " + filename);
}

void HttpSession::handle_list_images() {
    try {
        std::vector<ImageInfo> images = image_processor_->list_available_images();
        
        nlohmann::json response_json;
        response_json["images"] = nlohmann::json::array();
        
        for (const auto& image : images) {
            nlohmann::json image_info;
            image_info["filename"] = image.filename;
            image_info["path_id"] = image.path_id;
            image_info["upload_time"] = image.upload_time;
            image_info["file_size"] = image.file_size;
            image_info["download_url"] = "/img/" + image.path_id;
            image_info["download_by_filename"] = "/download/" + image.filename;
            image_info["original_width"] = image.original_width;
            image_info["original_height"] = image.original_height;
            image_info["final_width"] = image.final_width;
            image_info["final_height"] = image.final_height;
            image_info["was_resized"] = image.was_resized;
            response_json["images"].push_back(image_info);
        }
        
        response_json["count"] = images.size();
        
        auto response = http::response<http::string_body>{http::status::ok, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = response_json.dump();
        response.prepare_payload();
        send_response(response);
        
    } catch (const std::exception& e) {
        auto response = http::response<http::string_body>{http::status::internal_server_error, req_.version()};
        response.set(http::field::server, "OCR Engine HTTP Server");
        response.set(http::field::content_type, "application/json");
        response.keep_alive(req_.keep_alive());
        response.body() = R"({"error": "Failed to list images"})";
        response.prepare_payload();
        send_response(response);
        
        LOG_ERROR("Failed to list images: " + std::string(e.what()));
    }
}

void HttpSession::handle_not_found() {
    auto response = http::response<http::string_body>{http::status::not_found, req_.version()};
    response.set(http::field::server, "OCR Engine HTTP Server");
    response.set(http::field::content_type, "application/json");
    response.keep_alive(req_.keep_alive());
    response.body() = R"({"error": "Not found"})";
    response.prepare_payload();
    send_response(response);
}

HttpServer::HttpServer(net::io_context& ioc, const HttpConfig& config, std::shared_ptr<ImageProcessor> processor)
    : ioc_(ioc), acceptor_(net::make_strand(ioc)), image_processor_(processor), config_(config) {
    
    auto const address = net::ip::make_address(config_.host);
    tcp::endpoint endpoint{address, static_cast<unsigned short>(config_.port)};
    
    beast::error_code ec;
    acceptor_.open(endpoint.protocol(), ec);
    if (ec) {
        throw std::runtime_error("Failed to open HTTP acceptor: " + ec.message());
    }
    
    acceptor_.set_option(net::socket_base::reuse_address(true), ec);
    if (ec) {
        throw std::runtime_error("Failed to set HTTP reuse address: " + ec.message());
    }
    
    acceptor_.bind(endpoint, ec);
    if (ec) {
        throw std::runtime_error("Failed to bind HTTP to port " + std::to_string(config_.port) + ": " + ec.message());
    }
    
    acceptor_.listen(net::socket_base::max_listen_connections, ec);
    if (ec) {
        throw std::runtime_error("Failed to listen on HTTP: " + ec.message());
    }
    
    LOG_INFO("HTTP server listening on " + config_.host + ":" + std::to_string(config_.port));
}

void HttpServer::run() {
    do_accept();
}

void HttpServer::do_accept() {
    acceptor_.async_accept(
        net::make_strand(ioc_),
        beast::bind_front_handler(
            &HttpServer::on_accept,
            this));
}

void HttpServer::on_accept(beast::error_code ec, tcp::socket socket) {
    if (ec) {
        LOG_ERROR("HTTP accept error: " + ec.message());
    } else {
        std::make_shared<HttpSession>(std::move(socket), image_processor_, config_.static_files_path)->start();
    }
    
    do_accept();
}
