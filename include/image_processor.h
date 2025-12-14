#ifndef IMAGE_PROCESSOR_H
#define IMAGE_PROCESSOR_H

#include <string>
#include <vector>
#include <mutex>
#include <memory>
#include <unordered_map>

struct ImageInfo {
    std::string filename;
    std::string path_id;
    std::string upload_time;
    size_t file_size;
    int original_width;
    int original_height;
    int final_width;
    int final_height;
    bool was_resized;
};

class ImageProcessor {
private:
    std::string images_directory;
    std::vector<std::string> allowed_extensions;
    int max_images;
    int max_width;
    int max_height;
    double downscale_factor;
    std::mutex storage_mutex;
    std::unordered_map<std::string, ImageInfo> path_id_map;
    std::unordered_map<std::string, std::string> filename_to_id;
    
    std::string generate_filename(const std::string& extension);
    std::string generate_path_id();
    bool is_valid_extension(const std::string& extension);
    std::string base64_decode(const std::string& encoded);
    bool save_image_data(const std::vector<uint8_t>& data, const std::string& filename);
    void save_mappings();
    void load_mappings();
    
    // Image processing methods
    std::vector<uint8_t> process_image_resolution(const std::vector<uint8_t>& image_data, 
                                                  const std::string& extension, 
                                                  ImageInfo& info);
    std::vector<uint8_t> resize_image(const std::vector<uint8_t>& image_data,
                                      int original_width, int original_height,
                                      int new_width, int new_height, int channels);
    void get_image_dimensions(const std::vector<uint8_t>& image_data, int& width, int& height);
    std::vector<uint8_t> encode_image(const std::vector<uint8_t>& pixel_data,
                                      int width, int height, int channels,
                                      const std::string& extension);
    
public:
    ImageProcessor(const std::string& dir, const std::vector<std::string>& extensions, 
                   int max_imgs, int max_w, int max_h, double downscale_factor);
    
    ImageInfo process_base64_image(const std::string& base64_data);
    bool delete_image(const std::string& path_id);
    std::vector<ImageInfo> list_available_images();
    bool image_exists_by_id(const std::string& path_id);
    bool image_exists_by_filename(const std::string& filename);
    std::string get_image_path_by_id(const std::string& path_id);
    std::string get_image_path_by_filename(const std::string& filename);
    ImageInfo get_image_info(const std::string& path_id);
};

#endif // IMAGE_PROCESSOR_H
