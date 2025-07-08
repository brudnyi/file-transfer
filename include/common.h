#ifndef COMMON_H
#define COMMON_H

/**
 * @file common.h
 * @brief Общие определения, константы, утилиты и классы, используемые во всем проекте
 * @details Этот файл содержит базовую функциональность и служебные классы, 
 * которые используются всеми компонентами системы передачи файлов.
 */

#include <string>
#include <iostream>
#include <cstdint>
#include <vector>
#include <chrono>
#include <mutex>

/**
 * @brief Заголовочные файлы, специфичные для платформы
 * @details Включаются необходимые библиотеки в зависимости от операционной системы
 */
#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <unistd.h>
    #include <sys/socket.h>
    #include <sys/types.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <fcntl.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

namespace ft {

/**
 * @brief Основные константы, используемые в проекте
 */
constexpr int DEFAULT_PORT = 8080;   ///< Порт сервера по умолчанию для соединений
constexpr size_t BUFFER_SIZE = 8192; ///< Размер буфера для операций передачи данных

/**
 * @brief Коды возврата для функций, обозначающие успешное выполнение или различные типы ошибок
 */
enum class Result {
    SUCCESS,         ///< Операция успешно завершена
    ERROR_SOCKET,    ///< Ошибка создания или инициализации сокета
    ERROR_CONNECTION, ///< Ошибка установления соединения
    ERROR_SEND,      ///< Ошибка отправки данных по сети
    ERROR_RECEIVE,   ///< Ошибка получения данных из сети
    ERROR_FILE,      ///< Ошибка операции с файлом (чтение, запись, открытие и т.д.)
    ERROR_PARAMETER, ///< Недопустимый параметр, переданный функции
    ERROR_TIMEOUT    ///< Истекло время ожидания операции
};

/**
 * @brief Класс для работы с сокетами, предоставляющий статические методы для операций с сетевыми соединениями
 * @details Обрабатывает платформенно-зависимые операции с сокетами через унифицированный интерфейс
 */
class Socket {
public:
    /**
     * @brief Инициализация библиотеки сокетов (необходимо для систем Windows)
     * @return Результат, указывающий на успех или ошибку
     */
    static Result initialize();
    
    /**
     * @brief Очистка ресурсов библиотеки сокетов (необходимо для систем Windows)
     */
    static void cleanup();
    
    /**
     * @brief Создание TCP сокета
     * @return Дескриптор сокета или INVALID_SOCKET при ошибке
     */
    static int createTcpSocket();
    
    /**
     * @brief Установка параметров сокета для улучшения производительности
     * @param socket Дескриптор сокета
     * @return true в случае успеха, false в противном случае
     */
    static bool setSocketOptions(int socket);
    
    /**
     * @brief Закрытие сокета и освобождение его ресурсов
     * @param socket Дескриптор сокета для закрытия
     */
    static void closeSocket(int socket);
    
    /**
     * @brief Получение сообщения о последней ошибке сокета
     * @return Строка, содержащая сообщение об ошибке
     */
    static std::string getErrorMessage();
};

/**
 * @brief Утилитарный класс для работы со строками, содержащий полезные методы обработки текста
 */
class StringUtils {
public:
    /**
     * @brief Разделить строку на части, используя указанный разделитель
     * @param str Строка для разделения
     * @param delimiter Символ, используемый в качестве разделителя
     * @return Вектор, содержащий части разделенной строки
     */
    static std::vector<std::string> split(const std::string& str, char delimiter);
    
    /**
     * @brief Удалить пробельные символы из начала и конца строки
     * @param str Строка для обрезки
     * @return Обрезанная строка
     */
    static std::string trim(const std::string& str);
    
    /**
     * @brief Получить базовое имя (имя файла) из пути
     * @param path Путь для обработки
     * @return Часть пути, содержащая базовое имя
     */
    static std::string getBasename(const std::string& path);
    
    /**
     * @brief Получить часть пути, содержащую директорию
     * @param path Путь для обработки
     * @return Часть пути, содержащая директорию
     */
    static std::string getDirname(const std::string& path);
    
    /**
     * @brief Форматировать размер в байтах в удобочитаемую строку (КБ, МБ, ГБ)
     * @param bytes Размер в байтах для форматирования
     * @return Форматированная строка, представляющая размер
     */
    static std::string formatSize(uint64_t bytes);
    
    /**
     * @brief Форматировать время в секундах в удобочитаемую строку
     * @param seconds Время в секундах для форматирования
     * @return Форматированная строка, представляющая время
     */
    static std::string formatTime(double seconds);
};

/**
 * @brief Утилитарный класс для работы с консолью, позволяющий отображать прогресс операций и управлять выводом
 */
class ConsoleUtils {
public:
    /**
     * @brief Отображение индикатора прогресса и статистики передачи
     * @param percentage Процент завершения (0-100)
     * @param bytesReceived Количество полученных байтов на данный момент
     * @param totalBytes Общее количество байтов для получения
     * @param speed Скорость передачи в байтах в секунду
     */
    static void showProgress(float percentage, uint64_t bytesReceived, uint64_t totalBytes, double speed);
    
    /**
     * @brief Очистить текущую строку консоли
     */
    static void clearLine();
    
    /**
     * @brief Скрыть курсор консоли
     */
    static void hideCursor();
    
    /**
     * @brief Показать курсор консоли
     */
    static void showCursor();

private:
    static std::mutex consoleMutex_; ///< Мьютекс для потокобезопасных операций с консолью
};

/**
 * @brief Класс для измерения скорости передачи данных и отслеживания времени выполнения операций
 */
class TransferTimer {
public:
    /**
     * @brief Конструктор инициализирует таймер значениями по умолчанию
     */
    TransferTimer();
    
    /**
     * @brief Запустить таймер
     */
    void start();
    
    /**
     * @brief Обновить статистику передачи с новыми данными
     * @param bytesTransferred Текущий общий объем переданных байтов
     */
    void update(uint64_t bytesTransferred);
    
    /**
     * @brief Получить прошедшее время с момента запуска таймера
     * @return Прошедшее время в секундах
     */
    double getElapsedSeconds() const;
    
    /**
     * @brief Получить текущую скорость передачи
     * @return Скорость в мегабайтах в секунду
     */
    double getSpeedMBps() const;

private:
    std::chrono::time_point<std::chrono::high_resolution_clock> startTime_;     ///< Момент времени, когда таймер был запущен
    std::chrono::time_point<std::chrono::high_resolution_clock> lastUpdateTime_; ///< Момент времени последнего обновления
    uint64_t lastBytes_;    ///< Байты, переданные при последнем обновлении
    uint64_t totalBytes_;   ///< Общее количество переданных байтов
    double speedMBps_;      ///< Текущая скорость в мегабайтах в секунду
};

} // namespace ft

#endif // COMMON_H
