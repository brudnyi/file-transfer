# FileTransfer Protocol Implementation

A robust and efficient implementation of a custom file transfer protocol with resume capability, designed for reliable file transfers over potentially unstable network connections.

## Features

- 📡 Custom binary protocol for efficient data transfer
- ⚡ Chunk-based file transfer for better performance
- 🔄 Resume capability for interrupted transfers
- ✅ Checksum verification for data integrity
- 🔒 Basic access control
- 🛡️ Error handling and status reporting

## Protocol Overview

### Client-Server Interaction

```
Client                                           Server
  |                                                |
  |---------------REQUEST_FILE------------------>  |
  |                                                |
  |  <---------------FILE_STATUS----------------   |
  |                                                |
  |  <---------------FILE_INFO-----------------   |
  |                                                |
  |---------------REQUEST_CHUNK--------------->   |
  |                                                |
  |  <---------------FILE_CHUNK----------------   |
  |                                                |
  |---------------REQUEST_CHUNK--------------->   |
  |                                                |
  |  <---------------FILE_CHUNK----------------   |
  |                ...                             |
  |                                                |
  |  <------------TRANSFER_COMPLETE-----------    |
  |                                                |

      Resume Transfer Scenario:

  |                                                |
  |  X (connection interrupted)                    |
  |                                                |
  |---------------RESUME_TRANSFER-------------->  |
  |                                                |
  |  <---------------FILE_INFO-----------------   |
  |                                                |
  |---------------REQUEST_CHUNK--------------->   |
  |                                                |
  |  <---------------FILE_CHUNK----------------   |
  |                ...                             |
  |                                                |
  |  <------------TRANSFER_COMPLETE-----------    |
  |                                                |
```

## Protocol Specification

### Header Format

All messages use the following binary header structure:

| Field       | Type      | Size (bytes) | Description                           |
|-------------|-----------|--------------|---------------------------------------|
| magic       | uint32_t  | 4            | Protocol identifier                   |
| version     | uint8_t   | 1            | Protocol version (currently 1)        |
| command     | uint8_t   | 1            | Command code defining message type    |
| payloadSize | uint32_t  | 4            | Size of payload following the header  |

Total header size: 10 bytes

### Command Codes

| Command Code      | Value | Description                              |
|------------------|-------|------------------------------------------|
| REQUEST_FILE     | 1     | Client requests file by name             |
| FILE_STATUS      | 2     | Server responds with file availability   |
| FILE_INFO        | 3     | Server sends file metadata               |
| REQUEST_CHUNK    | 4     | Client requests specific chunk           |
| FILE_CHUNK       | 5     | Server sends file chunk                  |
| RESUME_TRANSFER  | 6     | Client requests transfer resumption      |
| TRANSFER_COMPLETE| 7     | Server signals transfer completion       |
| ERROR            | 8     | Error message                            |

### Status Codes

| Status Code           | Value | Description                               |
|----------------------|-------|-------------------------------------------|
| SUCCESS               | 0     | Operation completed successfully          |
| FILE_NOT_FOUND        | 1     | Requested file not found                  |
| ACCESS_DENIED         | 2     | Access to requested file denied           |
| INTERNAL_ERROR        | 3     | Server encountered internal error         |
| INVALID_RESUME_POSITION| 4    | Cannot resume from specified position     |

## Building and Running

### Prerequisites

- C++ compiler with C++17 support
- CMake 3.10 or higher

### Build Instructions

```bash
# Clone the repository
git clone https://github.com/yourusername/filetransfer-protocol.git
cd filetransfer-protocol

# Build the project
./build.sh
```

### Running the Server

```bash
./run_server.sh
```
