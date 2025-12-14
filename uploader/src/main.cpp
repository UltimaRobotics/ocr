#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <boost/asio.hpp>
#include <boost/beast.hpp>
#include <nlohmann/json.hpp>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>

namespace beast = boost::beast;
namespace websocket = beast::websocket;
namespace net = boost::asio;
using tcp = boost::asio::ip::tcp;

// Base64 encoding function
std::string base64_encode(const std::vector<uint8_t>& binary_data) {
    BIO *bio, *b64;
    BUF_MEM *bufferPtr;

    b64 = BIO_new(BIO_f_base64());
    bio = BIO_new(BIO_s_mem());
    bio = BIO_push(b64, bio);

    BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
    BIO_write(bio, binary_data.data(), binary_data.size());
    BIO_flush(bio);
    BIO_get_mem_ptr(bio, &bufferPtr);

    std::string result(bufferPtr->data, bufferPtr->length);
    BIO_free_all(bio);

    return result;
}

// Read image file and convert to base64 data URL
std::string image_to_data_url(const std::string& image_path) {
    std::ifstream file(image_path, std::ios::binary);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open image file: " + image_path);
    }

    // Read file content
    std::vector<uint8_t> buffer(std::istreambuf_iterator<char>(file), {});
    file.close();

    // Determine file extension for MIME type
    std::string extension = image_path.substr(image_path.find_last_of('.') + 1);
    std::string mime_type;
    if (extension == "jpg" || extension == "jpeg") {
        mime_type = "image/jpeg";
    } else if (extension == "png") {
        mime_type = "image/png";
    } else if (extension == "gif") {
        mime_type = "image/gif";
    } else if (extension == "bmp") {
        mime_type = "image/bmp";
    } else {
        mime_type = "image/jpeg"; // Default
    }

    // Encode to base64 and create data URL
    std::string base64_data = base64_encode(buffer);
    return "data:" + mime_type + ";base64," + base64_data;
}

// WebSocket client configuration
struct ClientConfig {
    std::string host;
    int port;
    std::string target;
};

// Load configuration from JSON file
ClientConfig load_config(const std::string& config_path) {
    std::ifstream file(config_path);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open config file: " + config_path);
    }

    nlohmann::json config;
    file >> config;

    ClientConfig client_config;
    
    // Extract WebSocket configuration
    if (config.contains("websocket")) {
        auto ws_config = config["websocket"];
        client_config.host = ws_config.value("host", "127.0.0.1");
        client_config.port = ws_config.value("port", 9000);
    } else {
        client_config.host = "127.0.0.1";
        client_config.port = 9000;
    }
    
    client_config.target = "/";

    return client_config;
}

// WebSocket upload function
void upload_image(const ClientConfig& config, const std::string& data_url) {
    try {
        net::io_context ioc;

        // Resolve the host address
        tcp::resolver resolver{ioc};
        auto const results = resolver.resolve(config.host, std::to_string(config.port));

        // Create a WebSocket stream
        websocket::stream<tcp::socket> ws{ioc};

        // Make the connection on the IP address we get from a lookup
        auto ep = net::connect(ws.next_layer(), results);

        // Update the host_ string. This will provide the value of the
        // Host HTTP header during the WebSocket handshake.
        std::string host = config.host + ":" + std::to_string(ep.port());

        // Set a decorator to change the User-Agent of the handshake
        ws.set_option(websocket::stream_base::decorator(
            [](websocket::request_type& req)
            {
                req.set(beast::http::field::user_agent,
                    std::string(BOOST_BEAST_VERSION_STRING) + " ocr-uploader");
            }));

        // Perform the websocket handshake
        ws.handshake(host, config.target);

        // Create JSON message
        nlohmann::json message;
        message["type"] = "image_upload";
        message["data"] = data_url;

        // Send the message
        ws.write(net::buffer(message.dump()));

        // Receive the response
        beast::flat_buffer buffer;
        ws.read(buffer);

        // Parse and display response
        std::string response = beast::buffers_to_string(buffer.data());
        auto response_json = nlohmann::json::parse(response);
        
        std::cout << "Server response: " << response_json.dump(4) << std::endl;

        if (response_json["type"] == "upload_success") {
            std::cout << "\n[SUCCESS] Upload successful!" << std::endl;
            std::cout << "Filename: " << response_json["filename"] << std::endl;
            std::cout << "Path ID: " << response_json["path_id"] << std::endl;
            
            if (response_json.contains("download_url")) {
                std::cout << "Download URL: http://" << config.host << ":" << config.port << response_json["download_url"] << std::endl;
            }
            
            if (response_json.contains("original_width")) {
                std::cout << "Original size: " << response_json["original_width"] << "x" << response_json["original_height"] << std::endl;
                std::cout << "Final size: " << response_json["final_width"] << "x" << response_json["final_height"] << std::endl;
                std::cout << "Was resized: " << (response_json["was_resized"].get<bool>() ? "Yes" : "No") << std::endl;
            }
        } else {
            std::cout << "\n[ERROR] Upload failed: " << response_json.value("error", "Unknown error") << std::endl;
        }

        // Close the WebSocket connection
        ws.close(websocket::close_code::normal);

    } catch (const std::exception& e) {
        throw std::runtime_error("WebSocket error: " + std::string(e.what()));
    }
}

// Print usage information
void print_usage(const char* program_name) {
    std::cout << "Usage: " << program_name << " -i <image_path> -j <config_file>" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -i <image_path>  Path to the image file to upload" << std::endl;
    std::cout << "  -j <config_file> Path to JSON configuration file" << std::endl;
    std::cout << "  -h              Show this help message" << std::endl;
    std::cout << std::endl;
    std::cout << "Example:" << std::endl;
    std::cout << "  " << program_name << " -i photo.jpg -j config.json" << std::endl;
}

int main(int argc, char* argv[]) {
    std::string image_path;
    std::string config_path;

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-i") == 0 && i + 1 < argc) {
            image_path = argv[++i];
        } else if (strcmp(argv[i], "-j") == 0 && i + 1 < argc) {
            config_path = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0) {
            print_usage(argv[0]);
            return 0;
        } else {
            std::cerr << "Unknown option: " << argv[i] << std::endl;
            print_usage(argv[0]);
            return 1;
        }
    }

    // Validate arguments
    if (image_path.empty() || config_path.empty()) {
        std::cerr << "Error: Both -i and -j options are required" << std::endl;
        print_usage(argv[0]);
        return 1;
    }

    try {
        std::cout << "[CONFIG] Loading configuration from: " << config_path << std::endl;
        ClientConfig config = load_config(config_path);
        
        std::cout << "[IMAGE] Reading image file: " << image_path << std::endl;
        std::string data_url = image_to_data_url(image_path);
        
        std::cout << "[UPLOAD] Connecting to WebSocket server: " << config.host << ":" << config.port << std::endl;
        upload_image(config, data_url);
        
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
