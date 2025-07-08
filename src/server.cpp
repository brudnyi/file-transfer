#include "server.h"
#include "common.h"
#include <iostream>
#include <cstring>
#include <algorithm>
#include <functional>
#include <memory>
#include <thread>
#include <chrono>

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
#include <sys/stat.h>
#endif

namespace ft {

Server::Server(const std::string& rootDir, uint16_t port)
    : rootDirectory_(rootDir), port_(port), serverSocket_(-1), running_(false) {
}

Server::~Server() {
    stop();
}

bool Server::start() {
    if (running_) {
        std::cerr << "Server is already running" << std::endl;
        return false;
    }

    // Create server socket
    serverSocket_ = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket_ < 0) {
        std::cerr << "Failed to create server socket: " << Socket::getErrorMessage() << std::endl;
        return false;
    }

    // Set socket options
    int opt = 1;
    if (setsockopt(serverSocket_, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)) < 0) {
        std::cerr << "Failed to set socket options: " << Socket::getErrorMessage() << std::endl;
        Socket::closeSocket(serverSocket_);
        return false;
    }

    // Prepare server address
    struct sockaddr_in serverAddr;
    std::memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port_);

    // Bind socket
    if (bind(serverSocket_, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Failed to bind socket: " << Socket::getErrorMessage() << std::endl;
        Socket::closeSocket(serverSocket_);
        return false;
    }

    // Listen for connections
    if (listen(serverSocket_, SOMAXCONN) < 0) {
        std::cerr << "Failed to listen on socket: " << Socket::getErrorMessage() << std::endl;
        Socket::closeSocket(serverSocket_);
        return false;
    }

    running_ = true;

    // Start accept thread
    acceptThread_ = std::thread(&Server::acceptConnections, this);

    std::cout << "Server started on port " << port_ << " and serving from directory: " << rootDirectory_ << std::endl;
    return true;
}

void Server::stop() {
    if (!running_) {
        return;
    }

    running_ = false;

    // Close server socket to stop accept loop
    if (serverSocket_ >= 0) {
        Socket::closeSocket(serverSocket_);
        serverSocket_ = -1;
    }

    // Join accept thread
    if (acceptThread_.joinable()) {
        acceptThread_.join();
    }

    // Close all client connections
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        for (auto& session : clientSessions_) {
            session->isActive = false;
            if (session->socketFd >= 0) {
                Socket::closeSocket(session->socketFd);
                session->socketFd = -1;
            }
        }
    }

    // Wait for all client threads to finish
    {
        std::lock_guard<std::mutex> lock(sessionsMutex_);
        for (auto& session : clientSessions_) {
            if (session->thread.joinable()) {
                session->thread.join();
            }
        }
        clientSessions_.clear();
    }

    std::cout << "Server stopped" << std::endl;
}

bool Server::isRunning() const {
    return running_;
}

void Server::acceptConnections() {
    while (running_) {
        struct sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);

        // Accept connection
        int clientSocket = accept(serverSocket_, (struct sockaddr*)&clientAddr, &clientAddrLen);
        if (clientSocket < 0) {
            if (running_) {
                std::cerr << "Failed to accept connection: " << Socket::getErrorMessage() << std::endl;
            }
            break;
        }

        // Get client address
        char clientAddrStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &(clientAddr.sin_addr), clientAddrStr, INET_ADDRSTRLEN);
        std::string clientAddress = std::string(clientAddrStr) + ":" + std::to_string(ntohs(clientAddr.sin_port));

        std::cout << "New connection from " << clientAddress << std::endl;

        // Create client session
        auto session = std::make_shared<ClientSession>();
        session->socketFd = clientSocket;
        session->clientAddress = clientAddress;
        session->fileHandler = std::make_unique<FileHandler>();
        session->isActive = true;

        // Start client thread
        session->thread = std::thread(&Server::handleClient, this, session);

        // Add to sessions list
        {
            std::lock_guard<std::mutex> lock(sessionsMutex_);
            clientSessions_.push_back(session);

            // Clean up completed sessions
            clientSessions_.erase(
                std::remove_if(clientSessions_.begin(), clientSessions_.end(),
                    [](const auto& s) { return !s->isActive && !s->thread.joinable(); }),
                clientSessions_.end());
        }
    }
}

void Server::handleClient(std::shared_ptr<ClientSession> session) {
    try {
        std::vector<uint8_t> headerBuffer(sizeof(ProtocolHeader));

        while (session->isActive && running_) {
            std::memset(headerBuffer.data(), 0, headerBuffer.size());
            ssize_t receivedBytes = recv(session->socketFd, reinterpret_cast<char*>(headerBuffer.data()), headerBuffer.size(), 0);

            if (receivedBytes <= 0) {
                break;
            }

            if (receivedBytes != sizeof(ProtocolHeader)) {
                std::cerr << "Incomplete header received from " << session->clientAddress << std::endl;
                continue;
            }

            ProtocolHeader header;
            if (!Protocol::parseHeader(headerBuffer, header)) {
                std::cerr << "Invalid protocol header from " << session->clientAddress << std::endl;
                break;
            }

            std::vector<uint8_t> payload;
            if (header.payloadSize > 0) {
                payload = receiveData(session->socketFd, header.payloadSize);
                if (payload.size() != header.payloadSize) {
                    std::cerr << "Incomplete payload received from " << session->clientAddress << std::endl;
                    break;
                }
            }

            processMessage(session, header, payload);
        }
    } catch (const std::exception& e) {
        std::cerr << "Error handling client " << session->clientAddress << ": " << e.what() << std::endl;
    }

    std::cout << "Connection closed: " << session->clientAddress << std::endl;
    session->isActive = false;

    if (session->socketFd >= 0) {
        Socket::closeSocket(session->socketFd);
        session->socketFd = -1;
    }
}

void Server::processMessage(std::shared_ptr<ClientSession> session, const ProtocolHeader& header, const std::vector<uint8_t>& payload) {
    std::cout << "Received command " << Protocol::getCommandCodeString(header.command)
              << " from " << session->clientAddress << std::endl;

    switch (header.command) {
        case CommandCode::REQUEST_FILE:
            if (payload.size() >= sizeof(FileRequestMessage)) {
                const FileRequestMessage* request = reinterpret_cast<const FileRequestMessage*>(payload.data());
                handleFileRequest(session, request);
            }
            break;

        case CommandCode::REQUEST_CHUNK:
            if (payload.size() >= sizeof(ChunkRequestMessage)) {
                const ChunkRequestMessage* request = reinterpret_cast<const ChunkRequestMessage*>(payload.data());
                handleChunkRequest(session, request);
            }
            break;

        case CommandCode::RESUME_TRANSFER:
            if (payload.size() >= sizeof(ResumeTransferMessage)) {
                const ResumeTransferMessage* request = reinterpret_cast<const ResumeTransferMessage*>(payload.data());
                handleResumeTransfer(session, request);
            }
            break;

        default:
            std::cerr << "Unsupported command from " << session->clientAddress << std::endl;
            // Send error response
            ErrorMessage error;
            error.code = StatusCode::INTERNAL_ERROR;
            std::strncpy(error.message, "Unsupported command", sizeof(error.message));
            auto response = Protocol::serializeMessage(CommandCode::ERROR, &error, sizeof(error));
            sendData(session->socketFd, response);
            break;
    }
}

void Server::handleFileRequest(std::shared_ptr<ClientSession> session, const FileRequestMessage* request) {
    std::string filename = request->filename;
    std::string filePath = rootDirectory_ + "/" + filename;

    std::cout << "File request from " << session->clientAddress << " for file: " << filename << std::endl;

    if (!session->fileHandler->fileExists(filePath)) {
        FileStatusMessage status;
        status.status = StatusCode::FILE_NOT_FOUND;
        std::strncpy(status.message, "File not found", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    uint64_t fileSize = session->fileHandler->getFileSize(filePath);
    if (fileSize == 0) {
        FileStatusMessage status;
        status.status = StatusCode::INTERNAL_ERROR;
        std::strncpy(status.message, "Cannot get file size", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    if (!session->fileHandler->openFileForReading(filePath)) {
        FileStatusMessage status;
        status.status = StatusCode::ACCESS_DENIED;
        std::strncpy(status.message, "Cannot open file for reading", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    FileStatusMessage status;
    status.status = StatusCode::SUCCESS;
    std::strncpy(status.message, "File available for transfer", sizeof(status.message));

    auto statusResponse = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
    if (!sendData(session->socketFd, statusResponse)) {
        return;
    }

    FileInfoMessage fileInfo;
    fileInfo.fileSize = fileSize;
    fileInfo.checksum = Protocol::calculateChecksum(filePath);
    std::strncpy(fileInfo.filename, filename.c_str(), sizeof(fileInfo.filename));

    auto infoResponse = Protocol::serializeMessage(CommandCode::FILE_INFO, &fileInfo, sizeof(fileInfo));
    if (!sendData(session->socketFd, infoResponse)) {
        return;
    }

    std::cout << "File " << filename << " (" << fileSize << " bytes) is ready for transfer to "
              << session->clientAddress << std::endl;
}

void Server::handleChunkRequest(std::shared_ptr<ClientSession> session, const ChunkRequestMessage* request) {
    if (!session->fileHandler || session->fileHandler->getFilePath().empty()) {
        // No active file transfer
        ErrorMessage error;
        error.code = StatusCode::INTERNAL_ERROR;
        std::strncpy(error.message, "No active file transfer", sizeof(error.message));

        auto response = Protocol::serializeMessage(CommandCode::ERROR, &error, sizeof(error));
        sendData(session->socketFd, response);
        return;
    }

    // Read chunk
    std::vector<uint8_t> chunkData = session->fileHandler->readChunk(request->offset, request->size);

    if (chunkData.empty() && request->size > 0) {
        // Failed to read chunk
        ErrorMessage error;
        error.code = StatusCode::INTERNAL_ERROR;
        std::strncpy(error.message, "Failed to read file chunk", sizeof(error.message));

        auto response = Protocol::serializeMessage(CommandCode::ERROR, &error, sizeof(error));
        sendData(session->socketFd, response);
        return;
    }

    // Send chunk
    FileChunkMessage chunkHeader;
    chunkHeader.offset = request->offset;
    chunkHeader.size = static_cast<uint32_t>(chunkData.size());

    // First send the chunk header
    auto headerResponse = Protocol::serializeMessage(CommandCode::FILE_CHUNK, &chunkHeader, sizeof(chunkHeader));
    if (!sendData(session->socketFd, headerResponse)) {
        // Failed to send chunk header
        return;
    }

    // Then send the chunk data
    if (!chunkData.empty()) {
        if (send(session->socketFd, reinterpret_cast<const char*>(chunkData.data()), chunkData.size(), 0) != static_cast<ssize_t>(chunkData.size())) {
            std::cerr << "Failed to send chunk data: " << Socket::getErrorMessage() << std::endl;
            return;
        }
    }

    // Check if this was the last chunk
    uint64_t fileSize = session->fileHandler->getFileSize(session->fileHandler->getFilePath());
    if (request->offset + chunkData.size() >= fileSize) {
        // Send transfer complete message
        auto completeResponse = Protocol::serializeMessage(CommandCode::TRANSFER_COMPLETE, nullptr, 0);
        sendData(session->socketFd, completeResponse);

        std::cout << "File transfer completed to " << session->clientAddress << std::endl;
    }
}

void Server::handleResumeTransfer(std::shared_ptr<ClientSession> session, const ResumeTransferMessage* request) {
    std::string filename = request->filename;
    std::string filePath = rootDirectory_ + "/" + filename;
    uint64_t offset = request->offset;

    std::cout << "Resume request from " << session->clientAddress << " for file: " << filename
              << " at position " << offset << std::endl;

    // Check if file exists and is readable
    if (!session->fileHandler->fileExists(filePath)) {
        // File not found
        FileStatusMessage status;
        status.status = StatusCode::FILE_NOT_FOUND;
        std::strncpy(status.message, "File not found", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    // Get file size
    uint64_t fileSize = session->fileHandler->getFileSize(filePath);
    if (fileSize == 0) {
        // Cannot get file size
        FileStatusMessage status;
        status.status = StatusCode::INTERNAL_ERROR;
        std::strncpy(status.message, "Cannot get file size", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    // Check if resume position is valid
    if (offset > fileSize) {
        // Invalid resume position
        FileStatusMessage status;
        status.status = StatusCode::INVALID_RESUME_POSITION;
        std::strncpy(status.message, "Invalid resume position", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    // Try to open file
    if (!session->fileHandler->openFileForReading(filePath)) {
        // Cannot open file
        FileStatusMessage status;
        status.status = StatusCode::ACCESS_DENIED;
        std::strncpy(status.message, "Cannot open file for reading", sizeof(status.message));

        auto response = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
        sendData(session->socketFd, response);
        return;
    }

    // File is available, send success status
    FileStatusMessage status;
    status.status = StatusCode::SUCCESS;
    std::strncpy(status.message, "File available for resumed transfer", sizeof(status.message));

    auto statusResponse = Protocol::serializeMessage(CommandCode::FILE_STATUS, &status, sizeof(status));
    if (!sendData(session->socketFd, statusResponse)) {
        // Failed to send status
        return;
    }

    // Send file info
    FileInfoMessage fileInfo;
    fileInfo.fileSize = fileSize;
    fileInfo.checksum = Protocol::calculateChecksum(filePath);
    std::strncpy(fileInfo.filename, filename.c_str(), sizeof(fileInfo.filename));

    auto infoResponse = Protocol::serializeMessage(CommandCode::FILE_INFO, &fileInfo, sizeof(fileInfo));
    if (!sendData(session->socketFd, infoResponse)) {
        // Failed to send file info
        return;
    }

    std::cout << "File " << filename << " (" << fileSize << " bytes) is ready for resumed transfer to "
              << session->clientAddress << " from position " << offset << std::endl;
}

bool Server::sendData(int socketFd, const std::vector<uint8_t>& data) {
    if (data.empty()) {
        return true;
    }

    ssize_t sentBytes = send(socketFd, reinterpret_cast<const char*>(data.data()), data.size(), 0);
    if (sentBytes != static_cast<ssize_t>(data.size())) {
        std::cerr << "Failed to send data: " << Socket::getErrorMessage() << std::endl;
        return false;
    }

    return true;
}

std::vector<uint8_t> Server::receiveData(int socketFd, size_t expectedSize) {
    std::vector<uint8_t> buffer(expectedSize);
    size_t totalReceived = 0;

    while (totalReceived < expectedSize) {
        ssize_t receivedBytes = recv(socketFd, reinterpret_cast<char*>(buffer.data() + totalReceived),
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

} // namespace ft
