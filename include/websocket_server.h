#ifndef WEBSOCKET_SERVER_H
#define WEBSOCKET_SERVER_H

#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/asio/strand.hpp>
#include <memory>
#include <string>
#include <functional>
#include "config_parser.h"
#include "image_processor.h"

namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace net = boost::asio;
using tcp = boost::asio::ip::tcp;

class WebSocketSession : public std::enable_shared_from_this<WebSocketSession> {
private:
    websocket::stream<beast::tcp_stream> ws_;
    beast::flat_buffer buffer_;
    std::shared_ptr<ImageProcessor> image_processor_;
    
    void on_accept(beast::error_code ec);
    void do_read();
    void on_read(beast::error_code ec, std::size_t bytes_transferred);
    void on_write(beast::error_code ec, std::size_t bytes_transferred);
    
public:
    explicit WebSocketSession(tcp::socket&& socket, std::shared_ptr<ImageProcessor> processor);
    void start();
};

class WebSocketServer {
private:
    net::io_context& ioc_;
    tcp::acceptor acceptor_;
    std::shared_ptr<ImageProcessor> image_processor_;
    WebSocketConfig config_;
    
    void do_accept();
    void on_accept(beast::error_code ec, tcp::socket socket);
    
public:
    WebSocketServer(net::io_context& ioc, const WebSocketConfig& config, std::shared_ptr<ImageProcessor> processor);
    void run();
};

#endif // WEBSOCKET_SERVER_H
