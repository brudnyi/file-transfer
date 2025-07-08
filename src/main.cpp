/**
 * @file main.cpp
 * @brief Основной файл приложения для передачи файлов
 * @details Содержит точку входа в программу и обработку аргументов командной строки
 * для запуска в режиме клиента или сервера
 */

#include <iostream>
#include <string>
#include <cstring>
#include <memory>
#include "common.h"
#include "server.h"
#include "client.h"

/**
 * @brief Выводит информацию об использовании программы
 * @param programName Имя программы для отображения в справке
 * @details Отображает все доступные опции командной строки для режимов клиента и сервера
 */
void printUsage(const char* programName) {
    std::cout << "Usage:" << std::endl;
    std::cout << "  Server mode: " << programName << " --server [options]" << std::endl;
    std::cout << "  Client mode: " << programName << " --client [options]" << std::endl;
    std::cout << std::endl;
    std::cout << "Server options:" << std::endl;
    std::cout << "  --port <port>         Port to listen on (default: 8080)" << std::endl;
    std::cout << "  --dir <directory>     Directory to serve files from (default: current directory)" << std::endl;
    std::cout << std::endl;
    std::cout << "Client options:" << std::endl;
    std::cout << "  --server <address>    Server address to connect to (default: localhost)" << std::endl;
    std::cout << "  --port <port>         Server port to connect to (default: 8080)" << std::endl;
    std::cout << "  --dir <directory>     Directory to download files to (default: current directory)" << std::endl;
    std::cout << "  --get <filename>      Download a file" << std::endl;
    std::cout << "  --resume <filename>   Resume downloading a file" << std::endl;
}


/**
 * @brief Точка входа в программу
 * @param argc Количество аргументов командной строки
 * @param argv Массив аргументов командной строки
 * @return Код завершения программы
 * @details Разбирает аргументы командной строки и запускает программу в режиме клиента или сервера
 */
int main(int argc, char* argv[]) {
    // Проверка наличия аргументов командной строки
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    // Инициализация библиотеки сокетов
    ft::Socket::initialize();

    // Инициализация параметров по умолчанию
    bool isServer = false;            // Флаг режима сервера
    bool isClient = false;            // Флаг режима клиента
    std::string serverAddress = "localhost";  // Адрес сервера по умолчанию
    uint16_t port = ft::DEFAULT_PORT; // Порт по умолчанию
    std::string directory = ".";      // Директория по умолчанию (текущая)
    std::string filename;             // Имя файла для загрузки
    bool resumeMode = false;          // Флаг режима возобновления загрузки

    // Разбор аргументов командной строки
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--server") == 0) {
            isServer = true;  // Режим сервера
        } else if (strcmp(argv[i], "--client") == 0) {
            isClient = true;  // Режим клиента
        } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
            port = static_cast<uint16_t>(std::stoi(argv[++i]));  // Установка порта
        } else if (strcmp(argv[i], "--dir") == 0 && i + 1 < argc) {
            directory = argv[++i];  // Установка рабочей директории
        } else if (strcmp(argv[i], "--server") == 0 && i + 1 < argc) {
            serverAddress = argv[++i];  // Установка адреса сервера
        } else if (strcmp(argv[i], "--get") == 0 && i + 1 < argc) {
            filename = argv[++i];  // Имя файла для загрузки
        } else if (strcmp(argv[i], "--resume") == 0 && i + 1 < argc) {
            filename = argv[++i];  // Имя файла для возобновления загрузки
            resumeMode = true;     // Включение режима возобновления
        } else if (strcmp(argv[i], "--help") == 0) {
            printUsage(argv[0]);   // Отображение справки
            return 0;
        }
    }

    // Проверка корректности указанных режимов работы
    if (!isServer && !isClient) {
        std::cerr << "Error: Must specify either --server or --client mode" << std::endl;
        printUsage(argv[0]);
        return 1;
    }

    // Проверка что не указаны одновременно оба режима
    if (isServer && isClient) {
        std::cerr << "Error: Cannot be both server and client simultaneously" << std::endl;
        printUsage(argv[0]);
        return 1;
    }

    try {
        // Запуск в режиме сервера
        if (isServer) {
            std::cout << "Starting server on port " << port << " serving from directory: " << directory << std::endl;
            ft::Server server(directory, port);

            // Запуск сервера
            if (!server.start()) {
                std::cerr << "Failed to start server" << std::endl;
                return 1;
            }

            std::cout << "Server started. Press Enter to stop..." << std::endl;
            std::cin.get();

            // Остановка сервера при нажатии Enter
            server.stop();
            std::cout << "Server stopped" << std::endl;
        }
        // Запуск в режиме клиента
        else if (isClient) {
            std::cout << "Starting client connecting to " << serverAddress << ":" << port << std::endl;
            ft::Client client(serverAddress, port, directory);

            // Подключение к серверу
            if (!client.connect()) {
                std::cerr << "Failed to connect to server" << std::endl;
                return 1;
            }

            std::cout << "Connected to server" << std::endl;

            // Если указано имя файла, начинаем его загрузку
            if (!filename.empty()) {
                // Проверка режима возобновления загрузки
                if (resumeMode) {
                    // Определение позиции для возобновления по размеру существующего файла
                    ft::FileHandler fileHandler;
                    std::string filePath = directory + "/" + filename;

                    if (fileHandler.fileExists(filePath)) {
                        uint64_t fileSize = fileHandler.getFileSize(filePath);
                        std::cout << "Resuming download of " << filename << " from position " << fileSize << std::endl;
                        client.resumeTransfer(filename, fileSize);
                    } else {
                        std::cout << "File not found locally, starting new download" << std::endl;
                        client.requestFile(filename);
                    }
                }
                // Режим обычной загрузки файла с начала
                else {
                    std::cout << "Requesting file: " << filename << std::endl;
                    client.requestFile(filename);
                }

                // Запуск процесса загрузки файла
                client.downloadFile();
            } else {
                std::cout << "No file specified to download. Use --get <filename> or --resume <filename>" << std::endl;
            }

            // Отключение от сервера
            client.disconnect();
        }
    } catch (const std::exception& e) {
        // Обработка исключений, возникших в процессе работы программы
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    // Освобождение ресурсов библиотеки сокетов
    ft::Socket::cleanup();

    return 0;  // Успешное завершение программы
}
