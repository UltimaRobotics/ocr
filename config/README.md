# Configuration Files

This directory contains configuration files for the OCR Engine components.

## Files

### server.json
Complete configuration for the OCR Engine server including:
- WebSocket server settings
- HTTP server settings  
- Storage and image processing parameters
- Logging configuration

**Usage**: `./ocr_server config/server.json`

### uploader.json
Minimal configuration for the C++ uploader client including:
- WebSocket server connection settings
- HTTP server settings (for download URLs)

**Usage**: `./ocr_uploader -i image.jpg -j config/uploader.json`

## Configuration Structure

Both files share the same WebSocket configuration structure:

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
    }
}
```

## Default Values

- **WebSocket Host**: 127.0.0.1
- **WebSocket Port**: 9000
- **HTTP Host**: 127.0.0.1  
- **HTTP Port**: 8081

## Customization

You can create copies of these files for different environments:
- `config/dev.json` - Development settings
- `config/prod.json` - Production settings
- `config/test.json` - Test environment settings

Example:
```bash
# Use development configuration
./ocr_server config/dev.json

# Use production uploader configuration
./ocr_uploader -i image.jpg -j config/prod.json
```
