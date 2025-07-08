#ifndef CLIENT_H
#define CLIENT_H

/**
 * @file client.h
 * @brief Определение клиентской части системы передачи файлов
 * @details Содержит классы и методы для подключения к серверу, 
 * запроса и загрузки файлов
 */

#include <string>
#include <atomic>
#include <thread>
#include <memory>
#include <mutex>
#include <condition_variable>
#include "file_handler.h"
#include "protocol.h"

namespace ft {

/**
 * @brief Класс клиента для подключения к серверу и загрузки файлов
 * @details Предоставляет функциональность для установления соединения с сервером,
 * запроса файлов и их загрузки с возможностью возобновления прерванных передач
 */
class Client {
public:
    /**
     * @brief Конструктор создает клиента с заданными параметрами
     * @param serverAddress Адрес сервера для подключения
     * @param port Порт сервера для подключения
     * @param downloadDir Директория для сохранения загруженных файлов
     */
    Client(const std::string& serverAddress, uint16_t port, const std::string& downloadDir);
    ~Client();

    /**
     * @brief Устанавливает соединение с сервером по указанному адресу и порту
     * @return true если соединение успешно установлено, false в случае ошибки
     */
    bool connect();
    
    /**
     * @brief Отключается от сервера и освобождает ресурсы
     * @details Закрывает соединение и очищает все связанные с ним ресурсы
     */
    void disconnect();
    
    /**
     * @brief Проверяет, подключен ли клиент к серверу в настоящий момент
     * @return true если клиент подключен, false если не подключен
     */
    bool isConnected() const;
    
    /**
     * @brief Отправляет запрос на получение файла с указанным именем с сервера
     * @param filename Имя запрашиваемого файла
     * @return true если запрос успешно отправлен, false в случае ошибки
     */
    bool requestFile(const std::string& filename);
    
    /**
     * @brief Возобновляет передачу файла с указанной позиции
     * @param filename Имя файла для возобновления передачи
     * @param offset Позиция в байтах, с которой нужно возобновить передачу
     * @return true если запрос на возобновление успешно отправлен, false в случае ошибки
     */
    bool resumeTransfer(const std::string& filename, uint64_t offset);
    
    /**
     * @brief Запускает процесс загрузки файла после успешного запроса
     * @return true если загрузка успешно завершена, false в случае ошибки
     */
    bool downloadFile();
    
    /**
     * @brief Отменяет текущую операцию загрузки файла
     * @details Прерывает текущий процесс загрузки и освобождает связанные ресурсы
     */
    void cancelDownload();
    
    /**
     * @brief Обрабатывает сообщения, полученные от сервера
     * @details Выполняется в отдельном потоке и обрабатывает входящие сообщения от сервера
     */
    void processMessages();

private:
    /**
     * @brief Отправляет данные на сервер через сокет
     * @param data Вектор байтов для отправки
     * @return true если данные успешно отправлены, false в случае ошибки
     */
    bool sendData(const std::vector<uint8_t>& data);
    
    /**
     * @brief Получает данные от сервера через сокет
     * @param expectedSize Ожидаемый размер данных в байтах
     * @return Вектор полученных байтов
     */
    std::vector<uint8_t> receiveData(size_t expectedSize);
    
    /**
     * @brief Обрабатывает сообщение о статусе запрошенного файла
     * @param status Указатель на структуру с информацией о статусе файла
     */
    void handleFileStatus(const FileStatusMessage* status);
    
    /**
     * @brief Обрабатывает сообщение с информацией о файле
     * @param info Указатель на структуру с метаданными файла (размер, контрольная сумма)
     */
    void handleFileInfo(const FileInfoMessage* info);
    
    /**
     * @brief Обрабатывает сообщение с фрагментом файла и сохраняет его
     * @param header Указатель на заголовок фрагмента файла
     * @param data Вектор байтов с данными фрагмента
     */
    void handleFileChunk(const FileChunkMessage* header, const std::vector<uint8_t>& data);
    
    /**
     * @brief Обрабатывает сообщение о завершении передачи файла
     * @details Выполняет финальные операции после успешной загрузки файла
     */
    void handleTransferComplete();
    
    /**
     * @brief Обрабатывает сообщение об ошибке от сервера
     * @param error Указатель на структуру с информацией об ошибке
     */
    void handleError(const ErrorMessage* error);
    
    /**
     * @brief Отображает прогресс загрузки файла в консоли
     * @param currentOffset Текущая позиция в файле (количество загруженных байтов)
     * @param totalSize Общий размер файла в байтах
     */
    void displayProgress(uint64_t currentOffset, uint64_t totalSize);

    std::string serverAddress_;       ///< Адрес сервера для подключения
    uint16_t port_;                   ///< Порт сервера для подключения
    std::string downloadDirectory_;   ///< Директория для сохранения загруженных файлов
    int socket_;                      ///< Дескриптор сокета для соединения с сервером
    
    std::atomic<bool> connected_;     ///< Флаг состояния подключения к серверу
    std::atomic<bool> downloading_;   ///< Флаг активности процесса загрузки файла
    std::atomic<bool> cancelled_;     ///< Флаг отмены текущей операции загрузки
    
    std::string currentFilename_;     ///< Имя текущего загружаемого файла
    uint64_t currentFileSize_;        ///< Общий размер текущего файла
    uint64_t currentOffset_;          ///< Текущая позиция в загружаемом файле
    
    std::unique_ptr<FileHandler> fileHandler_;  ///< Обработчик файла для сохранения данных
    
    std::mutex clientMutex_;          ///< Мьютекс для синхронизации операций клиента
    std::condition_variable clientCV_; ///< Условная переменная для синхронизации
    
    std::thread messageThread_;       ///< Поток для обработки входящих сообщений от сервера
};

} // namespace ft

#endif // CLIENT_H