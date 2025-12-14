# OCR Engine Uploader - C++ WebSocket Client

A C++ command-line client for uploading images to the OCR Engine WebSocket server.

## Features

- **WebSocket Upload**: Connects to OCR Engine server via WebSocket
- **Image Processing**: Automatically converts images to base64 data URLs
- **Format Support**: Supports JPEG, PNG, GIF, BMP formats
- **Configuration**: Reads server connection parameters from JSON config
- **Rich Response**: Displays comprehensive upload results with metadata
- **Error Handling**: Robust error handling and user-friendly messages

## Building

The uploader is built automatically with the main OCR Engine project:

```bash
cd /path/to/ocr_engine
mkdir build
cd build
cmake ..
make -j$(nproc)
```

The uploader executable will be created at `build/uploader/ocr_uploader`.

## Usage

```bash
./ocr_uploader -i <image_path> -j <config_file>
```

### Options

- `-i <image_path>`  Path to the image file to upload
- `-j <config_file>` Path to JSON configuration file (same as server config)
- `-h`              Show help message

### Example

```bash
# Upload an image using the server's config file
./ocr_uploader -i photo.jpg -j config.json

# Upload an image from the images directory
./ocr_uploader -i images/processed_image.png -j config.json
```

## Configuration

The uploader reads WebSocket connection parameters from the same JSON configuration file used by the OCR Engine server:

```json
{
    "websocket": {
        "host": "127.0.0.1",
        "port": 9000,
        "max_connections": 10,
        "message_size_limit": 10485760
    },
    "http": {
        "host": "127.0.0.1",
        "port": 8081
    },
    "storage": {
        "max_width": 1920,
        "max_height": 1080,
        "downscale_factor": 0.75
    }
}
```

The uploader specifically uses the `websocket.host` and `websocket.port` settings.

## Output Example

```
[CONFIG] Loading configuration from: config.json
[IMAGE] Reading image file: photo.jpg
[UPLOAD] Connecting to WebSocket server: 127.0.0.1:9000
Server response: {
    "download_url": "/img/2541",
    "file_size": 118255,
    "filename": "1765753146_145602.jpg",
    "final_height": 1080,
    "final_width": 498,
    "message": "Image uploaded successfully",
    "original_height": 1080,
    "original_width": 498,
    "path_id": "2541",
    "type": "upload_success",
    "upload_time": "2025-12-14 22:59:06 UTC",
    "was_resized": false
}

[SUCCESS] Upload successful!
Filename: "1765753146_145602.jpg"
Path ID: "2541"
Download URL: http://127.0.0.1:9000"/img/2541"
Original size: 498x1080
Final size: 498x1080
Was resized: No
```

## Supported Image Formats

- **JPEG**: .jpg, .jpeg files
- **PNG**: .png files  
- **GIF**: .gif files
- **BMP**: .bmp files

Images are automatically converted to appropriate data URL format for WebSocket transmission.

## Dependencies

- **Boost.Beast**: WebSocket client implementation
- **OpenSSL**: Base64 encoding and crypto functions
- **nlohmann/json**: JSON parsing and generation
- **C++17**: Modern C++ features

## Error Handling

The uploader provides clear error messages for common issues:

- **File not found**: "Cannot open image file: [path]"
- **Config errors**: "Cannot open config file: [path]"
- **WebSocket errors**: "WebSocket error: [details]"
- **Upload failures**: Server error messages displayed clearly

## Integration with OCR Engine

The uploader is designed to work seamlessly with the OCR Engine server:

1. **Configuration Sharing**: Uses the same config.json as the server
2. **Protocol Compatibility**: Sends messages in the exact format expected by the server
3. **Response Handling**: Parses and displays all server response metadata
4. **Download URLs**: Provides ready-to-use HTTP download links

## Technical Details

### WebSocket Message Format

The uploader sends JSON messages in the format expected by the OCR Engine:

```json
{
    "type": "image_upload",
    "data": "data:image/jpeg;base64,/9j/4AAQSkZJRgABAQAAAQ..."
}
```

### Base64 Encoding

Images are automatically converted to base64 data URLs:
- Reads binary image file
- Detects MIME type from file extension
- Encodes to base64 using OpenSSL
- Formats as data URL for WebSocket transmission

### Response Parsing

The uploader parses and displays comprehensive server responses including:
- Upload success/failure status
- Generated filename and path ID
- Download URLs (by ID and filename)
- Image processing metadata (original/final dimensions)
- File size and upload timestamp

## Troubleshooting

### Connection Issues

```bash
# Verify server is running
curl http://127.0.0.1:8081/

# Check WebSocket port
netstat -an | grep 9000
```

### Configuration Issues

```bash
# Validate JSON config
python3 -m json.tool config.json

# Check WebSocket settings
cat config.json | grep websocket
```

### Image Issues

```bash
# Verify image file exists
ls -la photo.jpg

# Check file type
file photo.jpg
```

## License

This uploader client uses the same libraries as the OCR Engine server:
- **Boost.Beast**: Boost Software License
- **OpenSSL**: Apache License 2.0
- **nlohmann/json**: MIT License
