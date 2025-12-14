#include "image_processor.h"
#include "logger.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <random>
#include <filesystem>
#include <openssl/evp.h>
#include <openssl/bio.h>
#include <openssl/buffer.h>
#include <chrono>
#include <algorithm>
#include <nlohmann/json.hpp>

// stb_image implementation
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

// stb_image_write implementation
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

// stb_image_resize implementation
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include <stb_image_resize2.h>

ImageProcessor::ImageProcessor(const std::string& dir, const std::vector<std::string>& extensions, 
                               int max_imgs, int max_w, int max_h, double downscale_factor)
    : images_directory(dir), allowed_extensions(extensions), max_images(max_imgs), 
      max_width(max_w), max_height(max_h), downscale_factor(downscale_factor) {
    
    if (!std::filesystem::exists(images_directory)) {
        std::filesystem::create_directories(images_directory);
    }
    
    load_mappings();
}

std::string ImageProcessor::generate_filename(const std::string& extension) {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(100000, 999999);
    
    auto now = std::chrono::system_clock::now();
    auto timestamp = std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count();
    
    return std::to_string(timestamp) + "_" + std::to_string(dis(gen)) + "." + extension;
}

void ImageProcessor::get_image_dimensions(const std::vector<uint8_t>& image_data, int& width, int& height) {
    int comp;
    if (!stbi_info_from_memory(image_data.data(), image_data.size(), &width, &height, &comp)) {
        throw std::runtime_error("Failed to get image dimensions - invalid image format");
    }
}

std::vector<uint8_t> ImageProcessor::resize_image(const std::vector<uint8_t>& image_data,
                                                  int original_width, int original_height,
                                                  int new_width, int new_height, int channels) {
    std::vector<uint8_t> resized_data(new_width * new_height * channels);
    
    stbir_pixel_layout layout = STBIR_RGB;
    if (channels == 1) layout = STBIR_1CHANNEL;
    else if (channels == 3) layout = STBIR_RGB;
    else if (channels == 4) layout = STBIR_RGBA;
    
    unsigned char* result = stbir_resize_uint8_linear(
        image_data.data(), original_width, original_height, 0,
        resized_data.data(), new_width, new_height, 0, layout
    );
    
    if (!result) {
        throw std::runtime_error("Failed to resize image");
    }
    
    return resized_data;
}

std::vector<uint8_t> ImageProcessor::encode_image(const std::vector<uint8_t>& pixel_data,
                                                  int width, int height, int channels,
                                                  const std::string& extension) {
    std::vector<uint8_t> output_data;
    
    auto write_func = +[](void *context, void *data, int size) {
        std::vector<uint8_t> *output = static_cast<std::vector<uint8_t>*>(context);
        const uint8_t *bytes = static_cast<const uint8_t*>(data);
        output->insert(output->end(), bytes, bytes + size);
    };
    
    if (extension == "jpg" || extension == "jpeg") {
        if (!stbi_write_jpg_to_func(write_func, &output_data, width, height, channels, 
                                   pixel_data.data(), 90)) {
            throw std::runtime_error("Failed to encode JPEG image");
        }
    } else if (extension == "png") {
        if (!stbi_write_png_to_func(write_func, &output_data, width, height, channels,
                                   pixel_data.data(), width * channels)) {
            throw std::runtime_error("Failed to encode PNG image");
        }
    } else {
        // For other formats, default to JPEG
        if (!stbi_write_jpg_to_func(write_func, &output_data, width, height, channels,
                                   pixel_data.data(), 90)) {
            throw std::runtime_error("Failed to encode image as JPEG");
        }
    }
    
    return output_data;
}

std::vector<uint8_t> ImageProcessor::process_image_resolution(const std::vector<uint8_t>& image_data, 
                                                              const std::string& extension, 
                                                              ImageInfo& info) {
    // Get original dimensions
    int original_width, original_height;
    get_image_dimensions(image_data, original_width, original_height);
    
    info.original_width = original_width;
    info.original_height = original_height;
    info.final_width = original_width;
    info.final_height = original_height;
    info.was_resized = false;
    
    LOG_INFO("Image dimensions: " + std::to_string(original_width) + "x" + std::to_string(original_height));
    
    // Check if resizing is needed (exceeds max limits)
    if (original_width <= max_width && original_height <= max_height) {
        LOG_INFO("Image within resolution limits, no resizing needed");
        return image_data;
    }
    
    // Calculate new dimensions using downscale_factor while maintaining aspect ratio
    float aspect_ratio = static_cast<float>(original_width) / original_height;
    
    // Apply downscale_factor
    int new_width = static_cast<int>(original_width * downscale_factor);
    int new_height = static_cast<int>(original_height * downscale_factor);
    
    // Ensure scaled dimensions don't exceed max limits
    if (new_width > max_width) {
        new_width = max_width;
        new_height = static_cast<int>(max_width / aspect_ratio);
    }
    
    if (new_height > max_height) {
        new_height = max_height;
        new_width = static_cast<int>(max_height * aspect_ratio);
    }
    
    // Ensure dimensions are at least 1 pixel
    new_width = std::max(1, new_width);
    new_height = std::max(1, new_height);
    
    LOG_INFO("Resizing image from " + std::to_string(original_width) + "x" + 
             std::to_string(original_height) + " to " + std::to_string(new_width) + 
             "x" + std::to_string(new_height) + " (factor: " + 
             std::to_string(downscale_factor) + ")");
    
    // Load image data
    int channels;
    unsigned char* loaded_data = stbi_load_from_memory(image_data.data(), image_data.size(),
                                                      &original_width, &original_height, &channels, 0);
    
    if (!loaded_data) {
        throw std::runtime_error("Failed to load image data for resizing");
    }
    
    try {
        // Convert to vector for processing
        std::vector<uint8_t> input_data(loaded_data, loaded_data + original_width * original_height * channels);
        
        // Resize image
        std::vector<uint8_t> resized_data = resize_image(input_data, original_width, original_height,
                                                         new_width, new_height, channels);
        
        // Encode back to image format
        std::vector<uint8_t> output_data = encode_image(resized_data, new_width, new_height, channels, extension);
        
        // Update info
        info.final_width = new_width;
        info.final_height = new_height;
        info.was_resized = true;
        
        stbi_image_free(loaded_data);
        
        return output_data;
        
    } catch (const std::exception& e) {
        stbi_image_free(loaded_data);
        throw;
    }
}

std::string ImageProcessor::generate_path_id() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(1000, 9999);
    return std::to_string(dis(gen));
}

bool ImageProcessor::is_valid_extension(const std::string& extension) {
    for (const auto& ext : allowed_extensions) {
        if (ext == extension) {
            return true;
        }
    }
    return false;
}

std::string ImageProcessor::base64_decode(const std::string& encoded) {
    BIO *bio, *b64;
    int decode_length = encoded.length() * 3 / 4;
    std::vector<char> buffer(decode_length + 1);
    
    bio = BIO_new_mem_buf(encoded.data(), -1);
    b64 = BIO_new(BIO_f_base64());
    bio = BIO_push(b64, bio);
    
    BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
    decode_length = BIO_read(bio, buffer.data(), encoded.length());
    buffer[decode_length] = '\0';
    
    BIO_free_all(bio);
    
    return std::string(buffer.data(), decode_length);
}

bool ImageProcessor::save_image_data(const std::vector<uint8_t>& data, const std::string& filename) {
    std::string full_path = images_directory + "/" + filename;
    std::ofstream file(full_path, std::ios::binary);
    
    if (!file.is_open()) {
        return false;
    }
    
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
    file.close();
    
    return file.good();
}

void ImageProcessor::save_mappings() {
    std::string mapping_file = images_directory + "/mappings.json";
    nlohmann::json j;
    
    for (const auto& [path_id, info] : path_id_map) {
        j[path_id] = {
            {"filename", info.filename},
            {"upload_time", info.upload_time},
            {"file_size", info.file_size},
            {"original_width", info.original_width},
            {"original_height", info.original_height},
            {"final_width", info.final_width},
            {"final_height", info.final_height},
            {"was_resized", info.was_resized}
        };
    }
    
    std::ofstream file(mapping_file);
    if (file.is_open()) {
        file << j.dump(4);
    }
}

void ImageProcessor::load_mappings() {
    std::string mapping_file = images_directory + "/mappings.json";
    
    if (!std::filesystem::exists(mapping_file)) {
        return;
    }
    
    std::ifstream file(mapping_file);
    if (file.is_open()) {
        try {
            nlohmann::json j;
            file >> j;
            
            for (auto& [path_id, info_json] : j.items()) {
                ImageInfo info;
                info.filename = info_json["filename"];
                info.path_id = path_id;
                info.upload_time = info_json["upload_time"];
                info.file_size = info_json["file_size"];
                
                // Handle new resolution metadata (may not exist in old mappings)
                if (info_json.contains("original_width")) {
                    info.original_width = info_json["original_width"];
                    info.original_height = info_json["original_height"];
                    info.final_width = info_json["final_width"];
                    info.final_height = info_json["final_height"];
                    info.was_resized = info_json["was_resized"];
                } else {
                    // Set default values for old mappings
                    info.original_width = info.final_width = 0;
                    info.original_height = info.final_height = 0;
                    info.was_resized = false;
                }
                
                path_id_map[path_id] = info;
                filename_to_id[info.filename] = path_id;
            }
        } catch (const std::exception& e) {
            LOG_ERROR("Failed to load mappings: " + std::string(e.what()));
        }
    }
}

ImageInfo ImageProcessor::process_base64_image(const std::string& base64_data) {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    size_t comma_pos = base64_data.find(',');
    if (comma_pos == std::string::npos) {
        throw std::runtime_error("Invalid base64 data format");
    }
    
    std::string header = base64_data.substr(0, comma_pos);
    std::string encoded = base64_data.substr(comma_pos + 1);
    
    std::string extension = "jpg";
    if (header.find("image/png") != std::string::npos) {
        extension = "png";
    } else if (header.find("image/gif") != std::string::npos) {
        extension = "gif";
    } else if (header.find("image/bmp") != std::string::npos) {
        extension = "bmp";
    } else if (header.find("image/jpeg") != std::string::npos) {
        extension = "jpg";
    }
    
    if (!is_valid_extension(extension)) {
        throw std::runtime_error("Unsupported image extension: " + extension);
    }
    
    std::string decoded_data;
    try {
        decoded_data = base64_decode(encoded);
    } catch (const std::exception& e) {
        throw std::runtime_error("Base64 decoding failed: " + std::string(e.what()));
    }
    
    if (decoded_data.empty()) {
        throw std::runtime_error("Decoded image data is empty");
    }
    
    std::vector<uint8_t> image_data(decoded_data.begin(), decoded_data.end());
    std::string filename = generate_filename(extension);
    
    if (!save_image_data(image_data, filename)) {
        throw std::runtime_error("Failed to save image file: " + filename);
    }
    
    // Generate unique path ID
    std::string path_id;
    do {
        path_id = generate_path_id();
    } while (path_id_map.find(path_id) != path_id_map.end());
    
    // Create image info
    ImageInfo info;
    info.filename = filename;
    info.path_id = path_id;
    info.file_size = image_data.size();
    
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::gmtime(&time_t), "%Y-%m-%d %H:%M:%S UTC");
    info.upload_time = ss.str();
    
    // Process image resolution (resize if needed)
    std::vector<uint8_t> processed_image_data = process_image_resolution(image_data, extension, info);
    
    // Save the processed image
    if (!save_image_data(processed_image_data, filename)) {
        throw std::runtime_error("Failed to save processed image file: " + filename);
    }
    
    // Update file size after processing
    info.file_size = processed_image_data.size();
    
    // Store mappings
    path_id_map[path_id] = info;
    filename_to_id[filename] = path_id;
    
    save_mappings();
    
    return info;
}

bool ImageProcessor::delete_image(const std::string& path_id) {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    auto it = path_id_map.find(path_id);
    if (it == path_id_map.end()) {
        return false;
    }
    
    std::string filename = it->second.filename;
    std::string full_path = images_directory + "/" + filename;
    
    if (std::filesystem::exists(full_path)) {
        std::filesystem::remove(full_path);
    }
    
    path_id_map.erase(it);
    filename_to_id.erase(filename);
    
    save_mappings();
    
    return true;
}

std::vector<ImageInfo> ImageProcessor::list_available_images() {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    std::vector<ImageInfo> images;
    
    for (const auto& [path_id, info] : path_id_map) {
        // Check if file still exists
        std::string full_path = images_directory + "/" + info.filename;
        if (std::filesystem::exists(full_path)) {
            images.push_back(info);
        }
    }
    
    // Sort by upload time (newest first)
    std::sort(images.begin(), images.end(), 
        [](const ImageInfo& a, const ImageInfo& b) {
            return a.upload_time > b.upload_time;
        });
    
    return images;
}

bool ImageProcessor::image_exists_by_id(const std::string& path_id) {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    auto it = path_id_map.find(path_id);
    if (it == path_id_map.end()) {
        return false;
    }
    
    std::string full_path = images_directory + "/" + it->second.filename;
    return std::filesystem::exists(full_path);
}

bool ImageProcessor::image_exists_by_filename(const std::string& filename) {
    std::string full_path = images_directory + "/" + filename;
    return std::filesystem::exists(full_path);
}

std::string ImageProcessor::get_image_path_by_id(const std::string& path_id) {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    auto it = path_id_map.find(path_id);
    if (it == path_id_map.end()) {
        return "";
    }
    
    return images_directory + "/" + it->second.filename;
}

std::string ImageProcessor::get_image_path_by_filename(const std::string& filename) {
    return images_directory + "/" + filename;
}

ImageInfo ImageProcessor::get_image_info(const std::string& path_id) {
    std::lock_guard<std::mutex> lock(storage_mutex);
    
    auto it = path_id_map.find(path_id);
    if (it == path_id_map.end()) {
        throw std::runtime_error("Image not found: " + path_id);
    }
    
    return it->second;
}
