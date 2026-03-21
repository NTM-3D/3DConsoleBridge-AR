# 3DConsoleBridge-AR

3DConsoleBridge-AR is a project that lets you play native 3D console games (from PS3, PS4, Xbox 360, etc.) on your full SBS AR glasses like XREAL using 3DConsoleBridge.

See: https://github.com/NTM-3D/3DConsoleBridge.

---

## Features

- **Multiple Input Formats**: Support for Frame Packing, Half Side-by-Side, and Half Top-and-Bottom stereoscopic formats
- **Real-time Stereo Processing**: Direct3D 11 GPU-accelerated stereoscopic transformations
- **Performance Overlay**: Live FPS and latency monitoring with a minimalist overlay display
- **Hardware Accelerated Rendering**: Leverages GPU for fast video processing and stereo conversion
- **Configurable Output**: Supports multi-display setups including 3840x1080 stereoscopic displays
- **Live Device Detection**: Automatically detects and lists available capture devices
- **Format Selection**: Dynamic resolution and frame rate selection based on device capabilities

## System Requirements

- Windows 10 or later
- DirectX 11 compatible GPU

## Screenshots
**Menu:**  
![Menu](Images/menu.png)  

**Output with overlay activated:**  
![Output with overlay](Images/overlay_freeview.png)  
[FSBS version](Images/overlay.png)  

## Building

### Prerequisites

- Windows 10 or later
- CMake 3.25 or higher
- Microsoft Visual Studio 2022 (or compatible MSVC toolchain)

### Quick Build (Recommended)

Simply run the provided batch script:

```bash
build.bat
```

For a complete clean build from scratch:

```bash
build.bat -clean
```

This will automatically:
1. Create a build directory
2. Configure the project with CMake
3. Build the Release executable

The executable will be located at: `build/Release/3DConsoleBridge-AR.exe`

### Manual Build (Advanced)

If you prefer to build manually:

```bash
cd 3DConsoleBridge-AR-google
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Usage

1. **Start the Application**: Run `3DConsoleBridge-AR.exe`
2. **Configure Capture Device**: Select your capture device from the dropdown
3. **Choose Format**: Select the input stereoscopic format and resolution
4. **Start Capture**: Click the START button to begin capturing

### Keyboard Shortcuts

- **1**: Toggle bypass mode (disables stereoscopic transformation)
- **2**: Toggle performance overlay visibility
- **ESC**: Stop capture

### Stereoscopic Transformation

The application supports three stereoscopic formats:

- **Frame Packing**: Left and right images stacked vertically with blanking lines
- **Half Side-by-Side (Half SBS)**: Left and right images scaled to half width side-by-side
- **Half Top-and-Bottom (Half TAB)**: Left and right images scaled to half height top-to-bottom

All transformations are GPU-accelerated using HLSL pixel shaders.

## Performance Overlay

The performance overlay displays:
- **Input FPS**: Capture device frame rate
- **Output FPS**: Display output frame rate
- **Latency**: End-to-end latency in milliseconds

## Credits

This project uses the following open-source libraries and technologies:

- [3DToElse.fx (BlueSkyDefender)](https://github.com/BlueSkyDefender/Depth3D/blob/master/Other%20%20Shaders/3DToElse.fx)
- [Dear ImGui](https://github.com/ocornut/imgui)
- [Direct3D 11](https://docs.microsoft.com/en-us/windows/win32/direct3d11/atl-using-direct3d-11)
- [Windows Media Foundation](https://docs.microsoft.com/en-us/windows/win32/medfound/media-foundation-sdk)

### CMake
- **License**: BSD 3-Clause
- **Website**: https://cmake.org

## License

Unless otherwise specified, this project is provided as-is for research and development purposes.
