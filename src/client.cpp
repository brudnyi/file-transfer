#include "client.h"
#include "common.h"
#include <iostream>
#include <iomanip>
#include <cstring>
#include <thread>
#include <chrono>
#include <sstream>
#include <cmath>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
typedef int socklen_t;
#else
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <fcntl.h>
#endif

namespace ft {

Client::Client(const std::string& serverAddress, uint16_t port, const std::string& downloadDir)
    : serverAddress_(serverAddress), port_(port), downloadDirectory_(downloadDir), socket_(-1),
      connected_(false), downloading_(false), cancelled_(false),
      currentFileSize_(0), currentOffset_(0) {

    fileHandler_ = std::make_unique<FileHandler>();
}

Client::~Client() {
    disconnect();
}

bool Client::connect() {
    if (connected_) {
        std::cerr << "Already connected to server" << std::endl;
        return true;
    }

    // Create socket
    socket_ = ::socket(AF_INET, SOCK_STREAM, 0);
    if (socket_ < 0) {
        std::cerr << "Failed to create socket: " << Socket::getErrorMessage() << std::endl;
        return false;
    }

    // Set socket options
    int opt = 1;
    if (setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)) < 0) {
        std::cerr << "Failed to set socket options: " << Socket::getErrorMessage() << std::endl;
        Socket::closeSocket(socket_);
        socket_ = -1;
        return false;
    }

    // Resolve server address
    struct sockaddr_in serverAddr;
    std::memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port_);

    // Convert IP address from string to binary form
    if (inet_pton(AF_INET, serverAddress_.c_str(), &serverAddr.sin_addr) <= 0) {
        // Try to resolve hostname
        struct hostent* he = gethostbyname(serverAddress_.c_str());
        if (!he) {
            std::cerr << "Failed to resolve hostname: " << serverAddress_ << std::endl;
            Socket::closeSocket(socket_);
            socket_ = -1;
            return false;
        }
        std::memcpy(&serverAddr.sin_addr, he->h_addr_list[0], he->h_length);
    }

    // Connect to server
    if (::connect(socket_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Failed to connect to server: " << Socket::getErrorMessage() << std::endl;
        Socket::closeSocket(socket_);
        socket_ = -1;
        return false;
    }

    connected_ = true;
    downloading_ = false;
    cancelled_ = false;

    // Start message processing thread
    messageThread_ = std::thread(&Client::processMessages, this);

    std::cout << "Connected to server: " << serverAddress_ << ":" << port_ << std::endl;
    return true;
}

void Client::disconnect() {
    if (!connected_) {
        return;
    }

    // Signal message thread to stop
    connected_ = false;
    downloading_ = false;
    cancelled_ = true;

    // Notify waiting threads
    clientCV_.notify_all();

    // Close socket
    if (socket_ >= 0) {
        Socket::closeSocket(socket_);
        socket_ = -1;
    }

    // Wait for message thread to finish
    if (messageThread_.joinable()) {
        messageThread_.join();
    }

    std::cout << "Disconnected from server" << std::endl;
}

bool Client::isConnected() const {
    return connected_;
}

bool Client::requestFile(const std::string& filename) {
    if (!connected_) {
        std::cerr << "Not connected to server" << std::endl;
        return false;
    }

    if (downloading_) {
        std::cerr << "Already downloading a file" << std::endl;
        return false;
    }

    // Prepare file request
    FileRequestMessage request;
    std::memset(request.filename, 0, sizeof(request.filename));
    std::strncpy(request.filename, filename.c_str(), sizeof(request.filename) - 1);

    // Send request
    auto message = Protocol::serializeMessage(CommandCode::REQUEST_FILE, &request, sizeof(request));
    if (!sendData(message)) {
        std::cerr << "Failed to send file request" << std::endl;
        return false;
    }

    currentFilename_ = filename;
    currentOffset_ = 0;
    currentFileSize_ = 0;

    std::cout << "Requested file: " << filename << std::endl;
    return true;
}

bool Client::resumeTransfer(const std::string& filename, uint64_t offset) {
    if (!connected_) {
        std::cerr << "Not connected to server" << std::endl;
        return false;
    }

    if (downloading_) {
        std::cerr << "Already downloading a file" << std::endl;
        return false;
    }

    // Prepare resume request
    ResumeTransferMessage request;
    std::memset(request.filename, 0, sizeof(request.filename));
    std::strncpy(request.filename, filename.c_str(), sizeof(request.filename) - 1);
    request.offset = offset;

    // Send request
    auto message = Protocol::serializeMessage(CommandCode::RESUME_TRANSFER, &request, sizeof(request));
    if (!sendData(message)) {
        std::cerr << "Failed to send resume request" << std::endl;
        return false;
    }

    currentFilename_ = filename;
    currentOffset_ = offset;
    currentFileSize_ = 0;

    std::cout << "Requested to resume file: " << filename << " from offset: " << offset << std::endl;
    return true;
}

bool Client::downloadFile() {
    if (!connected_) {
        std::cerr << "Not connected to server" << std::endl;
        return false;
    }

    if (currentFilename_.empty()) {
        std::cerr << "No file requested" << std::endl;
        return false;
    }

    downloading_ = true;
    cancelled_ = false;

    // Wait for download to complete or be cancelled
    std::unique_lock<std::mutex> lock(clientMutex_);
    clientCV_.wait(lock, [this]() {
        return !downloading_ || !connected_ || cancelled_;
    });

    bool success = !cancelled_ && connected_;
    downloading_ = false;

    if (success) {
        std::cout << std::endl << "Download completed successfully: " << currentFilename_ << std::endl;
    } else if (cancelled_) {
        std::cout << std::endl << "Download cancelled: " << currentFilename_ << std::endl;
    } else {
        std::cout << std::endl << "Download failed: " << currentFilename_ << std::endl;
    }

    return success;
}

void Client::cancelDownload() {
    cancelled_ = true;
    downloading_ = false;
    clientCV_.notify_all();
}

void Client::processMessages() {
    TransferTimer timer;

    try {
        while (connected_) {
            // Receive header
            std::vector<uint8_t> headerBuffer(sizeof(ProtocolHeader));
            ssize_t receivedBytes = recv(socket_, reinterpret_cast<char*>(headerBuffer.data()), headerBuffer.size(), 0);

            if (receivedBytes <= 0) {
                // Connection closed or error
                break;
            }

            if (receivedBytes != sizeof(ProtocolHeader)) {
                std::cerr << "Incomplete header received" << std::endl;
                continue;
            }

            // Parse header
            ProtocolHeader header;
            if (!Protocol::parseHeader(headerBuffer, header)) {
                std::cerr << "Invalid protocol header" << std::endl;
                break;
            }

            // Receive payload if any
            std::vector<uint8_t> payload;
            if (header.payloadSize > 0) {
                payload = receiveData(header.payloadSize);
                if (payload.size() != header.payloadSize) {
                    std::cerr << "Incomplete payload received" << std::endl;
                    break;
                }
            }

            // Process message based on command
            switch (header.command) {
                case CommandCode::FILE_STATUS:
                    if (payload.size() >= sizeof(FileStatusMessage)) {
                        const FileStatusMessage* status = reinterpret_cast<const FileStatusMessage*>(payload.data());
                        handleFileStatus(status);
                    }
                    break;

                case CommandCode::FILE_INFO:
                    if (payload.size() >= sizeof(FileInfoMessage)) {
                        const FileInfoMessage* info = reinterpret_cast<const FileInfoMessage*>(payload.data());
                        handleFileInfo(info);
                        // Start the timer when we receive file info
                        timer.start();
                    }
                    break;

                case CommandCode::FILE_CHUNK: {
                    if (payload.size() >= sizeof(FileChunkMessage)) {
                        const FileChunkMessage* chunkHeader = reinterpret_cast<const FileChunkMessage*>(payload.data());

                        // Receive chunk data
                        std::vector<uint8_t> chunkData = receiveData(chunkHeader->size);
                        if (chunkData.size() == chunkHeader->size) {
                            handleFileChunk(chunkHeader, chunkData);

                            // Update timer with bytes received
                            timer.update(chunkData.size());

                            // Display progress
                            displayProgress(currentOffset_, currentFileSize_);

                            // Request next chunk if not cancelled
                            if (!cancelled_ && connected_ && downloading_) {
                                uint64_t nextOffset = chunkHeader->offset + chunkHeader->size;
                                uint32_t nextChunkSize = std::min(static_cast<uint64_t>(MAX_CHUNK_SIZE),
                                                                 currentFileSize_ - nextOffset);

                                if (nextOffset < currentFileSize_) {
                                    ChunkRequestMessage request;
                                    request.offset = nextOffset;
                                    request.size = nextChunkSize;

                                    auto message = Protocol::serializeMessage(CommandCode::REQUEST_CHUNK, &request, sizeof(request));
                                    sendData(message);
                                }
                            }
                        } else {
                            std::cerr << "Incomplete chunk data received" << std::endl;
                        }
                    }
                    break;
                }

                case CommandCode::TRANSFER_COMPLETE:
                    handleTransferComplete();
                    break;

                case CommandCode::ERROR:
                    if (payload.size() >= sizeof(ErrorMessage)) {
                        const ErrorMessage* error = reinterpret_cast<const ErrorMessage*>(payload.data());
                        handleError(error);
                    }
                    break;

                default:
                    std::cerr << "Unsupported command received: " << static_cast<int>(header.command) << std::endl;
                    break;
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error in message processing: " << e.what() << std::endl;
    }

    // Connection lost
    connected_ = false;
    downloading_ = false;
    clientCV_.notify_all();

    std::cout << std::endl << "Connection to server lost" << std::endl;
}

bool Client::sendData(const std::vector<uint8_t>& data) {
    if (!connected_ || socket_ < 0) {
        return false;
    }

    if (data.empty()) {
        return true;
    }

    ssize_t sentBytes = send(socket_, reinterpret_cast<const char*>(data.data()), data.size(), 0);
    if (sentBytes != static_cast<ssize_t>(data.size())) {
        std::cerr << "Failed to send data: " << Socket::getErrorMessage() << std::endl;
        return false;
    }

    return true;
}

std::vector<uint8_t> Client::receiveData(size_t expectedSize) {
    if (!connected_ || socket_ < 0) {
        return {};
    }

    std::vector<uint8_t> buffer(expectedSize);
    size_t totalReceived = 0;

    while (totalReceived < expectedSize && connected_ && !cancelled_) {
        ssize_t receivedBytes = recv(socket_, reinterpret_cast<char*>(buffer.data() + totalReceived),
                                    expectedSize - totalReceived, 0);

        if (receivedBytes <= 0) {
            // Connection closed or error
            buffer.resize(totalReceived);
            break;
        }

        totalReceived += receivedBytes;
    }

    return buffer;
}

void Client::handleFileStatus(const FileStatusMessage* status) {
    std::cout << "File status: " << Protocol::getStatusCodeString(status->status)
              << " - " << status->message << std::endl;

    if (status->status != StatusCode::SUCCESS) {
        // File not available or error
        downloading_ = false;
        clientCV_.notify_all();
    }
}

void Client::handleFileInfo(const FileInfoMessage* info) {
    currentFileSize_ = info->fileSize;
    std::string localFilename = info->filename;
    std::string filePath = downloadDirectory_ + "/" + localFilename;

    std::cout << "File info received: " << localFilename
              << " (Size: " << StringUtils::formatSize(info->fileSize)
              << ", Checksum: " << std::hex << info->checksum << std::dec << ")" << std::endl;

    // Open file for writing
    bool append = (currentOffset_ > 0);
    if (!fileHandler_->openFileForWriting(filePath, append)) {
        std::cerr << "Failed to open file for writing: " << filePath << std::endl;
        downloading_ = false;
        clientCV_.notify_all();
        return;
    }

    // Request first chunk
    uint32_t chunkSize = std::min(static_cast<uint64_t>(MAX_CHUNK_SIZE), currentFileSize_ - currentOffset_);
    ChunkRequestMessage request;
    request.offset = currentOffset_;
    request.size = chunkSize;

    auto message = Protocol::serializeMessage(CommandCode::REQUEST_CHUNK, &request, sizeof(request));
    if (!sendData(message)) {
        std::cerr << "Failed to request first chunk" << std::endl;
        downloading_ = false;
        clientCV_.notify_all();
        return;
    }

    std::cout << "Starting download" << (append ? " (resuming)" : "") << "..." << std::endl;
}

void Client::handleFileChunk(const FileChunkMessage* header, const std::vector<uint8_t>& data) {
    if (!downloading_ || cancelled_) {
        return;
    }

    // Write chunk to file
    if (!fileHandler_->writeChunk(header->offset, data)) {
        std::cerr << "Failed to write chunk at offset " << header->offset << std::endl;
        downloading_ = false;
        clientCV_.notify_all();
        return;
    }

    // Update current offset
    currentOffset_ = std::max(currentOffset_, header->offset + header->size);
}

void Client::handleTransferComplete() {
    if (!downloading_) {
        return;
    }

    // Close file
    fileHandler_->closeFile();

    // Signal download completion
    downloading_ = false;
    clientCV_.notify_all();
}

void Client::handleError(const ErrorMessage* error) {
    std::cerr << "Error received: " << Protocol::getStatusCodeString(error->code)
              << " - " << error->message << std::endl;

    // Signal download error
    downloading_ = false;
    clientCV_.notify_all();
}

void Client::displayProgress(uint64_t currentOffset, uint64_t totalSize) {
    if (totalSize == 0) {
        return;
    }

    float percentage = fileHandler_->calculateProgress(currentOffset, totalSize);

    // Clear line
    std::cout << "\r";

    // Calculate progress bar width
    const int barWidth = 40;
    int progressChars = static_cast<int>(percentage * barWidth / 100.0f);

    // Print progress bar
    std::cout << "[";
    for (int i = 0; i < barWidth; ++i) {
        if (i < progressChars) std::cout << "=";
        else if (i == progressChars) std::cout << ">";
        else std::cout << " ";
    }

    // Print percentage and transferred size
    std::cout << "] " << std::fixed << std::setprecision(1) << percentage << "% "
              << StringUtils::formatSize(currentOffset) << " / " << StringUtils::formatSize(totalSize);

    std::cout.flush();
}

} // namespace ft
