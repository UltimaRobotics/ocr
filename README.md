# OCR Engine - Advanced Image Processing Server

A high-performance C++ service that provides WebSocket and HTTP servers for image upload, processing, and download with advanced resolution management and individual path routing.

## Features

- **WebSocket Server**: Accepts base64 encoded images with comprehensive metadata
- **HTTP Server**: Serves images via multiple endpoints (by ID and filename)
- **Individual Image Paths**: Each uploaded image gets a unique HTTP path (`/img/{path_id}`)
- **Resolution Processing**: Automatic verification and configurable downscaling
- **Smart Scaling**: Hybrid approach with max limits and downscale factor
- **Multiple Download Methods**: Access images by path ID or filename
- **Enhanced Logging**: Download links and processing details in server logs
- **Thread-Safe**: Handles concurrent connections with mutex protection
- **Persistent Mapping**: URL mappings survive server restarts
- **JSON Configuration**: Flexible configuration with all processing parameters

## Dependencies

- C++17 or higher
- CMake 3.10 or higher
- Boost (Beast for WebSocket/HTTP)
- OpenSSL (for base64 decoding)
- nlohmann/json (for JSON parsing)
- stb_image libraries (for image processing)

## Building

```bash
cd /path/to/ocr_engine
mkdir build
cd build
cmake ..
make -j$(nproc)
```

## Running

```bash
# Use default config.json
./ocr_server

# Or specify custom config file
./ocr_server custom_config.json
```

## Configuration

Edit `config.json` to customize all server and processing settings:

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
        "port": 8081,
        "static_files_path": "./images",
        "max_file_size": 10485760
    },
    "storage": {
        "images_directory": "./images",
        "max_images": 1000,
        "max_width": 1920,
        "max_height": 1080,
        "downscale_factor": 0.75,
        "allowed_extensions": ["jpg", "jpeg", "png", "gif", "bmp"]
    },
    "logging": {
        "level": "info",
        "file": "./server.log",
        "max_file_size": 1048576
    }
}
```

### Configuration Parameters

- **max_width/max_height**: Maximum dimensions before processing
- **downscale_factor**: Scaling factor applied to oversized images (0.75 = 75% of original)
- **images_directory**: Storage location for processed images
- **mappings.json**: Persistent URL mapping file (auto-generated)

## API Usage

### WebSocket Upload

Connect to `ws://127.0.0.1:9000` and send:

```json
{
    "type": "image_upload",
    "data": "data:image/jpeg;base64,/9j/4AAQSkZJRgABAQAAAQ..."
}
```

**Enhanced Response:**
```json
{
    "type": "upload_success",
    "filename": "1640995200_123456.jpg",
    "path_id": "8339",
    "download_url": "/img/8339",
    "original_width": 736,
    "original_height": 1593,
    "final_width": 498,
    "final_height": 1080,
    "was_resized": true,
    "file_size": 118255,
    "upload_time": "2025-12-14 22:06:54 UTC",
    "message": "Image uploaded successfully"
}
```

### HTTP Endpoints

- `GET /` - Server information and available endpoints
- `GET /list` - List all uploaded images with metadata
- `GET /img/{path_id}` - Download image by unique path ID
- `GET /download/{filename}` - Download image by filename (traditional)
- `DELETE /img/{path_id}` - Delete image by path ID

### HTTP Examples

**List all images with metadata:**
```bash
curl http://127.0.0.1:8081/list
```

Response:
```json
{
    "count": 1,
    "images": [
        {
            "filename": "1640995200_123456.jpg",
            "path_id": "8339",
            "download_url": "/img/8339",
            "download_by_filename": "/download/1640995200_123456.jpg",
            "original_width": 736,
            "original_height": 1593,
            "final_width": 498,
            "final_height": 1080,
            "was_resized": true,
            "file_size": 118255,
            "upload_time": "2025-12-14 22:06:54 UTC"
        }
    ]
}
```

**Download by path ID (recommended):**
```bash
curl -O http://127.0.0.1:8081/img/8339
```

**Download by filename (legacy):**
```bash
curl -O http://127.0.0.1:8081/download/1640995200_123456.jpg
```

**Delete image:**
```bash
curl -X DELETE http://127.0.0.1:8081/img/8339
```

## Image Processing

### Resolution Management

The service automatically processes images using a hybrid approach:

1. **Detection**: Analyzes original dimensions using stb_image
2. **Threshold Check**: Verifies if image exceeds max_width/max_height
3. **Smart Scaling**: Applies downscale_factor to oversized images
4. **Limit Enforcement**: Ensures results stay within max dimensions
5. **Aspect Preservation**: Maintains original proportions throughout

### Processing Example

- **Input**: 3000×2000 pixels (exceeds 1920×1080 limits)
- **Factor Applied**: 0.75 → 2250×1500 pixels
- **Limit Applied**: Constrained to 1920×1080 pixels
- **Result**: 1296×864 pixels (maintains aspect ratio)

### Supported Formats

- **Input**: JPEG, PNG, GIF, BMP
- **Output**: Maintains original format (JPEG/PNG preserved, others converted to JPEG)
- **Quality**: High-quality linear interpolation via stb_image_resize2

## Python Client Example

```python
import asyncio
import websockets
import json
import base64

async def upload_image():
    # Read and encode image
    with open('test.jpg', 'rb') as f:
        image_data = f.read()
    
    # Create base64 data URL
    b64_data = base64.b64encode(image_data).decode('utf-8')
    data_url = f"data:image/jpeg;base64,{b64_data}"
    
    # WebSocket connection
    uri = "ws://127.0.0.1:9000"
    async with websockets.connect(uri) as websocket:
        message = {
            "type": "image_upload",
            "data": data_url
        }
        
        await websocket.send(json.dumps(message))
        response = await websocket.recv()
        result = json.loads(response)
        
        print(f"Upload successful!")
        print(f"Path ID: {result['path_id']}")
        print(f"Download URL: http://127.0.0.1:8081{result['download_url']}")
        print(f"Original size: {result['original_width']}x{result['original_height']}")
        print(f"Final size: {result['final_width']}x{result['final_height']}")
        print(f"Was resized: {result['was_resized']}")

asyncio.run(upload_image())
```

## Project Structure

```
ocr_engine/
├── CMakeLists.txt          # Build configuration
├── config.json             # Server configuration
├── README.md               # This documentation
├── test_websocket.py       # Python client example
├── include/                # Header files
│   ├── config_parser.h     # Configuration parsing
│   ├── logger.h            # Logging system
│   ├── image_processor.h   # Image processing logic
│   ├── websocket_server.h  # WebSocket server
│   └── http_server.h       # HTTP server
├── src/                    # Source files
│   ├── main.cpp            # Application entry point
│   ├── config_parser.cpp   # Configuration implementation
│   ├── logger.cpp          # Logging implementation
│   ├── image_processor.cpp # Image processing with stb
│   ├── websocket_server.cpp# WebSocket implementation
│   └── http_server.cpp     # HTTP implementation
├── include/                # stb header files
│   ├── stb_image.h         # Image loading
│   ├── stb_image_write.h   # Image encoding
│   └── stb_image_resize2.h # High-quality resizing
├── images/                 # Storage for processed images
└── mappings.json           # URL path mappings (auto-generated)
```

## Logging

Enhanced logging provides comprehensive information:

```
[2025-12-14 23:31:05.446] [INFO] Image dimensions: 736x1593
[2025-12-14 23:31:05.446] [INFO] Resizing image from 736x1593 to 498x1080 (factor: 0.750000)
[2025-12-14 23:31:05.530] [INFO] Image uploaded successfully: 1765751465_790429.jpg (ID: 7041, Original: 736x1593, Final: 498x1080)
[2025-12-14 23:31:05.530] [INFO] HTTP download links - By ID: http://127.0.0.1:8081/img/7041 | By filename: http://127.0.0.1:8081/download/1765751465_790429.jpg
```

### Log Levels
- **DEBUG**: Detailed processing information
- **INFO**: General operations and download links
- **WARNING**: Non-critical issues
- **ERROR**: Critical errors and failures

## Performance Features

- **Thread Safety**: Mutex-protected image storage and processing
- **Memory Efficiency**: Optimized stb_image processing pipeline
- **Concurrent Handling**: Multiple simultaneous WebSocket connections
- **Persistent Storage**: URL mappings survive server restarts
- **Smart Caching**: Efficient image metadata management

## Security Considerations

- **File Size Limits**: Configurable maximum upload sizes
- **Extension Validation**: Only allowed image formats accepted
- **Input Sanitization**: Comprehensive validation of all inputs
- **Thread Safety**: Protected file operations and data structures
- **Path Isolation**: Images stored in configured directory only

## Troubleshooting

### Common Issues

**Build fails with stb errors:**
```bash
# Ensure stb headers are in include/ directory
ls include/stb_*.h
```

**WebSocket connection refused:**
```bash
# Check if port is available
netstat -an | grep 9000
# Verify config.json host setting
```

**Images not processing:**
```bash
# Check logs for processing errors
tail -f server.log
# Verify image format is supported
```

### Debug Mode

Enable debug logging in config.json:
```json
{
    "logging": {
        "level": "debug"
    }
}
```

## License

This project uses the following libraries:
- **Boost Beast**: Boost Software License
- **stb_image**: Public Domain
- **nlohmann/json**: MIT License
- **OpenSSL**: Apache License 2.0

## Contributing

1. Fork the repository
2. Create a feature branch
3. Make your changes
4. Add tests if applicable
5. Submit a pull request

## Support

For issues and questions:
1. Check the troubleshooting section
2. Review server logs for error details
3. Verify configuration settings
4. Test with the provided Python client
