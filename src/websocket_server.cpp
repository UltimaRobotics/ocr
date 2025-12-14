#include "websocket_server.h"
#include "logger.h"
#include <nlohmann/json.hpp>
#include <boost/beast/http.hpp>
#include <iostream>

WebSocketSession::WebSocketSession(tcp::socket&& socket, std::shared_ptr<ImageProcessor> processor)
    : ws_(std::move(socket)), image_processor_(processor) {
    ws_.set_option(websocket::stream_base::decorator(
        [](websocket::response_type& res) {
            res.set(beast::http::field::server, "OCR Engine WebSocket Server");
        }));
}

void WebSocketSession::start() {
    LOG_INFO("New WebSocket session started");
    ws_.async_accept(
        beast::bind_front_handler(
            &WebSocketSession::on_accept,
            shared_from_this()));
}

void WebSocketSession::on_accept(beast::error_code ec) {
    if (ec) {
        LOG_ERROR("WebSocket accept error: " + ec.message());
        return;
    }
    do_read();
}

void WebSocketSession::do_read() {
    ws_.async_read(buffer_,
        beast::bind_front_handler(
            &WebSocketSession::on_read,
            shared_from_this()));
}

void WebSocketSession::on_read(beast::error_code ec, std::size_t bytes_transferred) {
    boost::ignore_unused(bytes_transferred);
    
    if (ec) {
        if (ec != websocket::error::closed) {
            LOG_ERROR("WebSocket read error: " + ec.message());
        }
        return;
    }
    
    try {
        std::ostringstream ss;
        ss << beast::make_printable(buffer_.data());
        std::string message = ss.str();
        buffer_.consume(buffer_.size());
        
        auto json_msg = nlohmann::json::parse(message);
        
        if (json_msg.contains("type") && json_msg["type"] == "image_upload" && json_msg.contains("data")) {
            std::string base64_data = json_msg["data"];
            
            try {
                ImageInfo image_info = image_processor_->process_base64_image(base64_data);
                
                nlohmann::json response;
                response["type"] = "upload_success";
                response["filename"] = image_info.filename;
                response["path_id"] = image_info.path_id;
                response["upload_time"] = image_info.upload_time;
                response["file_size"] = image_info.file_size;
                response["download_url"] = "/img/" + image_info.path_id;
                response["original_width"] = image_info.original_width;
                response["original_height"] = image_info.original_height;
                response["final_width"] = image_info.final_width;
                response["final_height"] = image_info.final_height;
                response["was_resized"] = image_info.was_resized;
                response["message"] = "Image uploaded successfully";
                
                ws_.async_write(
                    net::buffer(response.dump()),
                    beast::bind_front_handler(
                        &WebSocketSession::on_write,
                        shared_from_this()));
                
                LOG_INFO("Image uploaded successfully: " + image_info.filename + " (ID: " + image_info.path_id + 
                         ", Original: " + std::to_string(image_info.original_width) + "x" + 
                         std::to_string(image_info.original_height) + 
                         ", Final: " + std::to_string(image_info.final_width) + "x" + 
                         std::to_string(image_info.final_height) + ")");
                LOG_INFO("HTTP download links - By ID: http://127.0.0.1:8081/img/" + image_info.path_id + 
                         " | By filename: http://127.0.0.1:8081/download/" + image_info.filename);
                
            } catch (const std::exception& e) {
                nlohmann::json error_response;
                error_response["type"] = "upload_error";
                error_response["error"] = e.what();
                
                ws_.async_write(
                    net::buffer(error_response.dump()),
                    beast::bind_front_handler(
                        &WebSocketSession::on_write,
                        shared_from_this()));
                
                LOG_ERROR("Image upload failed: " + std::string(e.what()));
            }
        } else {
            nlohmann::json error_response;
            error_response["type"] = "error";
            error_response["error"] = "Invalid message format";
            
            ws_.async_write(
                net::buffer(error_response.dump()),
                beast::bind_front_handler(
                    &WebSocketSession::on_write,
                    shared_from_this()));
        }
        
    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error_response;
        error_response["type"] = "error";
        error_response["error"] = "JSON parse error";
        
        ws_.async_write(
            net::buffer(error_response.dump()),
            beast::bind_front_handler(
                &WebSocketSession::on_write,
                shared_from_this()));
        
        LOG_ERROR("JSON parse error in WebSocket message");
    }
    
    do_read();
}

void WebSocketSession::on_write(beast::error_code ec, std::size_t bytes_transferred) {
    boost::ignore_unused(bytes_transferred);
    
    if (ec) {
        LOG_ERROR("WebSocket write error: " + ec.message());
        return;
    }
}

WebSocketServer::WebSocketServer(net::io_context& ioc, const WebSocketConfig& config, std::shared_ptr<ImageProcessor> processor)
    : ioc_(ioc), acceptor_(net::make_strand(ioc)), image_processor_(processor), config_(config) {
    
    auto const address = net::ip::make_address(config_.host);
    tcp::endpoint endpoint{address, static_cast<unsigned short>(config_.port)};
    
    beast::error_code ec;
    acceptor_.open(endpoint.protocol(), ec);
    if (ec) {
        throw std::runtime_error("Failed to open acceptor: " + ec.message());
    }
    
    acceptor_.set_option(net::socket_base::reuse_address(true), ec);
    if (ec) {
        throw std::runtime_error("Failed to set reuse address: " + ec.message());
    }
    
    acceptor_.bind(endpoint, ec);
    if (ec) {
        throw std::runtime_error("Failed to bind to port " + std::to_string(config_.port) + ": " + ec.message());
    }
    
    acceptor_.listen(net::socket_base::max_listen_connections, ec);
    if (ec) {
        throw std::runtime_error("Failed to listen: " + ec.message());
    }
    
    LOG_INFO("WebSocket server listening on " + config_.host + ":" + std::to_string(config_.port));
}

void WebSocketServer::run() {
    do_accept();
}

void WebSocketServer::do_accept() {
    acceptor_.async_accept(
        net::make_strand(ioc_),
        beast::bind_front_handler(
            &WebSocketServer::on_accept,
            this));
}

void WebSocketServer::on_accept(beast::error_code ec, tcp::socket socket) {
    if (ec) {
        LOG_ERROR("WebSocket accept error: " + ec.message());
    } else {
        std::make_shared<WebSocketSession>(std::move(socket), image_processor_)->start();
    }
    
    do_accept();
}
