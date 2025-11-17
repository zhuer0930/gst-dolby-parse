# GStreamer Dolby Parse Plugin

A GStreamer audio parser plugin based on Dolby's libFramer library, supporting frame parsing for multiple Dolby audio formats.

## Project Structure

```
gstreamer-plugin/                    # Main project directory
├── src/                            # Our plugin source code
│   ├── gstdolbyparse.h
│   └── gstdolbyparse.cpp
├── libFramer/                      # Third-party libFramer library (reference only, no modifications)
│   ├── include/                    # libFramer header files
│   │   └── libFramer/
│   │       ├── Framer.hpp
│   │       ├── FramerFactory.hpp
│   │       └── ParsingHelpers.hpp
│   ├── src/                        # libFramer source code
│   │   └── libFramer/
│   │       ├── AC3Framer.cpp
│   │       ├── AC4Framer.cpp
│   │       ├── AdtsFramer.cpp
│   │       ├── LatmFramer.cpp
│   │       ├── LoasFramer.cpp
│   │       ├── MATFramer.cpp
│   │       ├── PcmFramer.cpp
│   │       ├── TransferFramer.cpp
│   │       ├── FramerFactory.cpp
│   │       └── ParsingHelpers.cpp
│   └── test/                       # libFramer test code
├── test/                           # Plugin test code
│   └── test_dolbyparse.cpp
├── examples/                       # Usage examples
│   └── simple_test.cpp
├── meson.build                     # Meson build file
├── CMakeLists.txt                  # CMake build file
├── config.h.in                     # Configuration template
└── README.md                       # This file
```

## Supported Formats

- **AC3/E-AC3** (Dolby Digital/Dolby Digital Plus)
- **AC4** (Dolby AC-4)
- **ADTS** (Audio Data Transport Stream)
- **LOAS** (Low Overhead Audio Stream)
- **LATM** (Low-overhead Audio Transport Multiplex)
- **MAT** (Metadata-enhanced Audio Transport)

## Features

- Automatic format detection and sync word recognition
- Complete frame boundary detection and parsing
- Stream property extraction (sample rate, channels, bitrate, etc.)
- High-precision parsing based on libFramer
- Support for GStreamer standard caps negotiation
- Memory-efficient buffer management

## Build Instructions

### Using Meson (Recommended)

```bash
# In the gstreamer-plugin directory
meson setup builddir
meson compile -C builddir
meson install -C builddir
```

### Using CMake

```bash
# In the gstreamer-plugin directory
mkdir build && cd build
cmake ..
make
make install
```

## Usage Examples

### Basic Usage

```bash
# Parse AC3 file
gst-launch-1.0 filesrc location=input.ac3 ! dolbyparse ! fakesink

# Parse and playback
gst-launch-1.0 filesrc location=input.ac3 ! dolbyparse ! avdec_ac3 ! audioconvert ! autoaudiosink

# Parse from network stream
gst-launch-1.0 souphttpsrc location=http://example.com/stream.ac3 ! dolbyparse ! fakesink
```

### Pipeline Integration

```bash
# Transcoding pipeline
gst-launch-1.0 filesrc location=input.ac3 ! dolbyparse ! avdec_ac3 ! audioconvert ! \
    lamemp3enc ! mp3parse ! filesink location=output.mp3

# Multi-format support
gst-launch-1.0 filesrc location=input.ac4 ! dolbyparse ! fakesink dump=true
```

## Plugin Properties

The plugin automatically detects input format and sets corresponding caps:

- `audio/x-ac3` - AC3 format
- `audio/x-eac3` - E-AC3 format  
- `audio/x-ac4` - AC4 format
- `audio/mpeg` - MPEG audio formats (ADTS/LOAS/LATM)
- `audio/x-dolby-mat` - MAT format

## Architecture Design

```
Input Data → Format Detection → libFramer Parsing → Frame Extraction → GStreamer Output
    ↓             ↓                    ↓                  ↓               ↓
Raw Stream   Sync Word ID      Frame Boundary       Complete Frame   Standard Caps
```

### Core Components

1. **GstDolbyParse**: Main parser class, inherits from GstBaseParse
2. **GstFramerListener**: libFramer event listener
3. **Format Detector**: Automatic audio format recognition
4. **Buffer Manager**: Efficient memory management

## Debugging

Enable debug output:

```bash
export GST_DEBUG=dolbyparse:5
gst-launch-1.0 filesrc location=test.ac3 ! dolbyparse ! fakesink
```

## Dependencies

- GStreamer >= 1.16
- GStreamer Base Plugins
- GStreamer PBUtils
- libFramer (included in project)
- C++14 compiler

## Third-Party Code

The `libFramer/` directory contains Dolby's libFramer library code, which is referenced as a dependency without modifications. This approach provides:

- Clear separation between our code and third-party code
- Easy maintenance and updates of the libFramer library
- Code traceability

## License

Based on LGPL license, consistent with GStreamer.

## Contributing

Issues and improvement suggestions are welcome!
