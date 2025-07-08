#ifndef SERVER_H
#define SERVER_H

/**
 * @file server.h
 * @brief Определение серверной части системы передачи файлов
 * @details Содержит классы и структуры, необходимые для работы сервера,
 * включая управление клиентскими сессиями и обработку запросов
 */

#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <unordered_map>
#include <memory>
#include <condition_variable>
#include "file_handler.h"
#include "protocol.h"

namespace ft {

/**
 * @brief Структура для хранения информации о подключенном клиенте и управления его сессией
 * @details Содержит все необходимые данные для обработки подключения клиента и связанные с ним ресурсы
 */
struct ClientSession {
    int socketFd;                               ///< Дескриптор сокета клиента
    std::string clientAddress;                  ///< IP-адрес клиента
    std::unique_ptr<FileHandler> fileHandler;   ///< Обработчик файла для данного клиента
    std::atomic<bool> isActive;                 ///< Флаг активности сессии
    std::thread thread;                         ///< Поток обработки клиента
    
    /**
     * @brief Конструктор по умолчанию
     * @details Инициализирует сессию клиента с неактивным состоянием
     */
    ClientSession() : socketFd(-1), isActive(false) {}
    
    /**
     * @brief Деструктор
     * @details Корректно останавливает работу сессии и ожидает завершения потока
     */
    ~ClientSession() {
        isActive = false;
        if (thread.joinable()) {
            thread.join();
        }
    }
};

/**
 * @brief Класс сервера, обрабатывающий подключения клиентов и запросы на передачу файлов
 * @details Реализует функциональность сервера для приема соединений, обработки запросов 
 * клиентов и отправки файлов по сети
 */
class Server {
public:
    /**
     * @brief Конструктор сервера
     * @param rootDir Корневая директория, из которой будут отдаваться файлы
     * @param port Порт для прослушивания входящих соединений
     */
    Server(const std::string& rootDir, uint16_t port);
    
    /**
     * @brief Деструктор
     * @details Освобождает ресурсы и останавливает сервер, если он ещё запущен
     */
    ~Server();

    /**
     * @brief Запуск сервера и начало прослушивания входящих соединений
     * @return true если сервер успешно запущен, false в случае ошибки
     */
    bool start();
    
    /**
     * @brief Остановка сервера и закрытие всех клиентских соединений
     */
    void stop();
    
    /**
     * @brief Проверка, запущен ли сервер в данный момент
     * @return true если сервер активен, false если остановлен
     */
    bool isRunning() const;

private:
    /**
     * @brief Метод для приема входящих подключений от клиентов
     * @details Выполняется в отдельном потоке и создает новую сессию для каждого подключения
     */
    void acceptConnections();
    
    /**
     * @brief Обработка подключения конкретного клиента в отдельном потоке
     * @param session Указатель на сессию клиента
     */
    void handleClient(std::shared_ptr<ClientSession> session);
    
    /**
     * @brief Обработка сообщений, полученных от клиента
     * @param session Указатель на сессию клиента
     * @param header Заголовок протокола полученного сообщения
     * @param payload Полезная нагрузка сообщения (данные)
     */
    void processMessage(std::shared_ptr<ClientSession> session, const ProtocolHeader& header, const std::vector<uint8_t>& payload);
    
    /**
     * @brief Обработка запроса на получение файла от клиента
     * @param session Указатель на сессию клиента
     * @param request Указатель на структуру запроса файла
     */
    void handleFileRequest(std::shared_ptr<ClientSession> session, const FileRequestMessage* request);
    
    /**
     * @brief Обработка запроса на получение фрагмента файла
     * @param session Указатель на сессию клиента
     * @param request Указатель на структуру запроса фрагмента
     */
    void handleChunkRequest(std::shared_ptr<ClientSession> session, const ChunkRequestMessage* request);
    
    /**
     * @brief Обработка запроса на возобновление передачи файла
     * @param session Указатель на сессию клиента
     * @param request Указатель на структуру запроса возобновления
     */
    void handleResumeTransfer(std::shared_ptr<ClientSession> session, const ResumeTransferMessage* request);
    
    /**
     * @brief Отправка данных клиенту по сокету
     * @param socketFd Дескриптор сокета клиента
     * @param data Вектор байтов для отправки
     * @return true если данные успешно отправлены, false в случае ошибки
     */
    bool sendData(int socketFd, const std::vector<uint8_t>& data);
    
    /**
     * @brief Получение данных от клиента по сокету
     * @param socketFd Дескриптор сокета клиента
     * @param expectedSize Ожидаемый размер данных в байтах
     * @return Вектор полученных байтов
     */
    std::vector<uint8_t> receiveData(int socketFd, size_t expectedSize);

    std::string rootDirectory_;    ///< Корневая директория, в которой находятся файлы для отправки
    uint16_t port_;                ///< Порт, на котором сервер принимает подключения
    int serverSocket_;             ///< Дескриптор серверного сокета
    std::atomic<bool> running_;    ///< Флаг, указывающий, запущен ли сервер
    
    std::vector<std::shared_ptr<ClientSession>> clientSessions_;    ///< Список активных клиентских сессий
    std::mutex sessionsMutex_;                                      ///< Мьютекс для синхронизации доступа к списку сессий
    
    std::thread acceptThread_;     ///< Поток для приема новых подключений
};

} // namespace ft

#endif // SERVER_H