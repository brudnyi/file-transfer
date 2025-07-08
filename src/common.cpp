/**
 * @file common.cpp
 * @brief Реализация общих функциональных возможностей проекта
 * @details Реализует общие функциональные возможности, используемые во всем проекте, 
 * включая сетевые операции, работу со строками и вывод в консоль
 */

#include "common.h"
#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>
#include <chrono>
#include <algorithm>
#include <thread>

namespace ft {

/**
 * @brief Мьютекс для синхронизации вывода в консоль
 */
std::mutex ConsoleUtils::consoleMutex_;

/**
 * @brief Инициализация библиотеки сокетов (необходимо для Windows)
 * @return Код результата операции
 */
Result Socket::initialize() {
#ifdef _WIN32
    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        return Result::ERROR_SOCKET;
    }
#endif
    return Result::SUCCESS;
}

/**
 * @brief Освобождение ресурсов библиотеки сокетов
 */
void Socket::cleanup() {
#ifdef _WIN32
    WSACleanup();
#endif
}

/**
 * @brief Создание TCP сокета для сетевого взаимодействия
 * @return Дескриптор созданного сокета или INVALID_SOCKET при ошибке
 */
int Socket::createTcpSocket() {
    return socket(AF_INET, SOCK_STREAM, 0);
}

/**
 * @brief Настройка параметров сокета
 * @param socket Дескриптор сокета для настройки
 * @return true при успешной настройке, false при ошибке
 * @details Устанавливает SO_REUSEADDR для быстрого повторного использования порта
 */
bool Socket::setSocketOptions(int socket) {
    int opt = 1;
    if (setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)) < 0) {
        return false;
    }
    return true;
}

/**
 * @brief Закрытие сокета и освобождение связанных ресурсов
 * @param socket Дескриптор сокета для закрытия
 */
void Socket::closeSocket(int socket) {
    if (socket >= 0) {
#ifdef _WIN32
        closesocket(socket);
#else
        close(socket);
#endif
    }
}

/**
 * @brief Получение текстового описания последней ошибки сокета
 * @return Строка с описанием ошибки
 * @details Учитывает особенности платформы (Windows или UNIX)
 */
std::string Socket::getErrorMessage() {
#ifdef _WIN32
    DWORD errorCode = WSAGetLastError();
    char* message = nullptr;
    FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        NULL, errorCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&message, 0, NULL);
    std::string errorMessage = message ? message : "Unknown error";
    if (message) {
        LocalFree(message);
    }
    return errorMessage;
#else
    return std::string(strerror(errno));
#endif
}

/**
 * @brief Разделение строки на подстроки по указанному разделителю
 * @param str Исходная строка для разделения
 * @param delimiter Символ-разделитель
 * @return Вектор подстрок
 */
std::vector<std::string> StringUtils::split(const std::string& str, char delimiter) {
    std::vector<std::string> tokens;
    std::stringstream ss(str);
    std::string token;

    while (std::getline(ss, token, delimiter)) {
        tokens.push_back(token);
    }

    return tokens;
}

/**
 * @brief Удаление пробельных символов в начале и конце строки
 * @param str Исходная строка для обработки
 * @return Обработанная строка без пробельных символов по краям
 */
std::string StringUtils::trim(const std::string& str) {
    const std::string whitespace = " \t\n\r\f\v";

    const auto start = str.find_first_not_of(whitespace);
    if (start == std::string::npos) {
        return "";
    }

    const auto end = str.find_last_not_of(whitespace);
    return str.substr(start, end - start + 1);
}

/**
 * @brief Извлечение имени файла из полного пути
 * @param path Полный путь к файлу
 * @return Имя файла без пути (аналог basename в POSIX)
 */
std::string StringUtils::getBasename(const std::string& path) {
    size_t lastSlash = path.find_last_of("/\\");
    return (lastSlash == std::string::npos) ? path : path.substr(lastSlash + 1);
}

/**
 * @brief Извлечение пути к директории из полного пути
 * @param path Полный путь к файлу
 * @return Путь к директории (аналог dirname в POSIX)
 */
std::string StringUtils::getDirname(const std::string& path) {
    size_t lastSlash = path.find_last_of("/\\");
    return (lastSlash == std::string::npos) ? "." : path.substr(0, lastSlash);
}

/**
 * @brief Форматирование размера файла в человекочитаемый вид
 * @param bytes Размер в байтах
 * @return Форматированная строка с размером (байты, КБ, МБ, ГБ, ТБ)
 */
std::string StringUtils::formatSize(uint64_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    int unitIndex = 0;
    double size = static_cast<double>(bytes);

    while (size >= 1024.0 && unitIndex < 4) {
        size /= 1024.0;
        unitIndex++;
    }

    std::stringstream ss;
    ss << std::fixed << std::setprecision(2) << size << " " << units[unitIndex];
    return ss.str();
}

/**
 * @brief Форматирование времени в секундах в человекочитаемый вид
 * @param seconds Время в секундах
 * @return Форматированная строка со временем (часы, минуты, секунды)
 */
std::string StringUtils::formatTime(double seconds) {
    int h = static_cast<int>(seconds) / 3600;
    int m = (static_cast<int>(seconds) % 3600) / 60;
    int s = static_cast<int>(seconds) % 60;

    std::stringstream ss;
    if (h > 0) {
        ss << h << "h ";
    }
    if (h > 0 || m > 0) {
        ss << m << "m ";
    }
    ss << s << "s";

    return ss.str();
}

/**
 * @brief Отображение индикатора прогресса загрузки файла
 * @param percentage Процент завершения (0-100)
 * @param bytesReceived Количество полученных байтов
 * @param totalBytes Общий размер файла в байтах
 * @param speed Скорость передачи в МБ/с
 * @details Отображает визуальный индикатор прогресса с информацией о размере и скорости
 */
void ConsoleUtils::showProgress(float percentage, uint64_t bytesReceived, uint64_t totalBytes, double speed) {
    std::lock_guard<std::mutex> lock(consoleMutex_);

    // Clear line
    std::cout << "\r";

    // Progress bar
    const int barWidth = 40;
    int progressChars = static_cast<int>(percentage * barWidth / 100.0f);

    std::cout << "[";
    for (int i = 0; i < barWidth; ++i) {
        if (i < progressChars) std::cout << "=";
        else if (i == progressChars) std::cout << ">";
        else std::cout << " ";
    }

    // Progress information
    std::cout << "] " << std::fixed << std::setprecision(1) << percentage << "% "
              << StringUtils::formatSize(bytesReceived) << " / " << StringUtils::formatSize(totalBytes)
              << " (" << std::setprecision(2) << speed << " MB/s)";

    std::cout.flush();
}

/**
 * @brief Очистка текущей строки в консоли
 * @details Используется для обновления информации о прогрессе
 */
void ConsoleUtils::clearLine() {
    std::lock_guard<std::mutex> lock(consoleMutex_);

    // Move to the beginning of the line and clear it
    std::cout << "\r";
    for (int i = 0; i < 80; ++i) {
        std::cout << " ";
    }
    std::cout << "\r";
    std::cout.flush();
}

/**
 * @brief Скрытие курсора консоли
 * @details Используется для улучшения отображения прогресса
 */
void ConsoleUtils::hideCursor() {
#ifdef _WIN32
    HANDLE consoleHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(consoleHandle, &cursorInfo);
    cursorInfo.bVisible = false;
    SetConsoleCursorInfo(consoleHandle, &cursorInfo);
#else
    std::cout << "\033[?25l";
#endif
}

/**
 * @brief Восстановление отображения курсора консоли
 * @details Используется после завершения операции с прогрессом
 */
void ConsoleUtils::showCursor() {
#ifdef _WIN32
    HANDLE consoleHandle = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(consoleHandle, &cursorInfo);
    cursorInfo.bVisible = true;
    SetConsoleCursorInfo(consoleHandle, &cursorInfo);
#else
    std::cout << "\033[?25h";
#endif
}

/**
 * @brief Конструктор класса TransferTimer
 * @details Инициализирует счетчики и метрики передачи данных
 */
TransferTimer::TransferTimer()
    : lastBytes_(0), totalBytes_(0), speedMBps_(0.0) {
}

/**
 * @brief Запуск таймера
 * @details Сбрасывает счетчики перед началом передачи данных
 */
void TransferTimer::start() {
    startTime_ = std::chrono::high_resolution_clock::now();
    lastUpdateTime_ = startTime_;
    lastBytes_ = 0;
    totalBytes_ = 0;
    speedMBps_ = 0.0;
}

/**
 * @brief Обновление метрик передачи данных
 * @param bytesTransferred Количество переданных байтов с момента последнего обновления
 * @details Обновляет статистику и рассчитывает текущую скорость передачи
 */
void TransferTimer::update(uint64_t bytesTransferred) {
    auto now = std::chrono::high_resolution_clock::now();
    auto elapsed = std::chrono::duration_cast<std::chrono::duration<double>>(now - lastUpdateTime_).count();

    totalBytes_ += bytesTransferred;

    // Only update speed after a reasonable time interval (100ms)
    if (elapsed >= 0.1) {
        speedMBps_ = static_cast<double>(totalBytes_ - lastBytes_) / (elapsed * 1024 * 1024);
        lastUpdateTime_ = now;
        lastBytes_ = totalBytes_;
    }
}

/**
 * @brief Получение времени, прошедшего с начала передачи
 * @return Время в секундах
 */
double TransferTimer::getElapsedSeconds() const {
    auto now = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::duration<double>>(now - startTime_).count();
}

/**
 * @brief Получение текущей скорости передачи данных
 * @return Скорость в МБ/с
 */
double TransferTimer::getSpeedMBps() const {
    return speedMBps_;
}

} // namespace ft
