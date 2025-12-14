#ifndef HTTP_SERVER_H
#define HTTP_SERVER_H

#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio/strand.hpp>
#include <memory>
#include <string>
#include "config_parser.h"
#include "image_processor.h"

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = boost::asio::ip::tcp;

class HttpSession : public std::enable_shared_from_this<HttpSession> {
private:
    beast::tcp_stream stream_;
    beast::flat_buffer buffer_;
    http::request<http::string_body> req_;
    std::shared_ptr<ImageProcessor> image_processor_;
    std::string static_files_path_;
    
    void read_request();
    void process_request(beast::error_code ec, std::size_t bytes_transferred);
    void send_response(http::response<http::string_body> response);
    void handle_file_request(const std::string& filename);
    void handle_image_by_id(const std::string& path_id);
    void handle_delete_image(const std::string& path_id);
    void handle_list_images();
    void handle_not_found();
    
public:
    explicit HttpSession(tcp::socket&& socket, std::shared_ptr<ImageProcessor> processor, const std::string& static_path);
    void start();
};

class HttpServer {
private:
    net::io_context& ioc_;
    tcp::acceptor acceptor_;
    std::shared_ptr<ImageProcessor> image_processor_;
    HttpConfig config_;
    
    void do_accept();
    void on_accept(beast::error_code ec, tcp::socket socket);
    
public:
    HttpServer(net::io_context& ioc, const HttpConfig& config, std::shared_ptr<ImageProcessor> processor);
    void run();
};

#endif // HTTP_SERVER_H
