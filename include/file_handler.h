#ifndef FILE_HANDLER_H
#define FILE_HANDLER_H

/**
 * @file file_handler.h
 * @brief Определение класса для работы с файлами
 * @details Содержит класс для потокобезопасной работы с файлами, 
 * поддерживающий операции чтения и записи фрагментов
 */

#include <string>
#include <fstream>
#include <mutex>
#include <memory>
#include <cstdint>
#include <vector>

namespace ft {

/**
 * @brief Класс для безопасной работы с файлами, поддерживающий операции чтения/записи фрагментов
 * @details Предоставляет потокобезопасные методы для операций с файлами, 
 * включая частичное чтение и запись данных
 */
class FileHandler {
public:
    /**
     * @brief Конструктор по умолчанию
     */
    FileHandler();
    
    /**
     * @brief Деструктор
     * @details Закрывает открытый файл и освобождает ресурсы
     */
    ~FileHandler();

    /**
     * @brief Проверяет существование файла
     * @param filePath Путь к проверяемому файлу
     * @return true если файл существует, false в противном случае
     */
    bool fileExists(const std::string& filePath);
    
    /**
     * @brief Получает размер файла
     * @param filePath Путь к файлу
     * @return Размер файла в байтах
     */
    uint64_t getFileSize(const std::string& filePath);
    
    /**
     * @brief Открывает файл для чтения
     * @param filePath Путь к файлу
     * @return true если файл успешно открыт, false в случае ошибки
     */
    bool openFileForReading(const std::string& filePath);

    /**
     * @brief Открывает файл для записи
     * @param filePath Путь к файлу
     * @param append Если true, данные будут добавляться в конец файла, если false - файл будет перезаписан
     * @return true если файл успешно открыт, false в случае ошибки
     */
    bool openFileForWriting(const std::string& filePath, bool append = false);

    /**
     * @brief Читает фрагмент данных из указанной позиции в файле
     * @param offset Начальная позиция в файле для чтения (в байтах)
     * @param size Размер читаемого фрагмента (в байтах)
     * @return Вектор байтов с прочитанными данными
     */
    std::vector<uint8_t> readChunk(uint64_t offset, uint32_t size);

    /**
     * @brief Записывает фрагмент данных в указанную позицию в файле
     * @param offset Начальная позиция в файле для записи (в байтах)
     * @param data Вектор байтов с данными для записи
     * @return true если запись выполнена успешно, false в случае ошибки
     */
    bool writeChunk(uint64_t offset, const std::vector<uint8_t>& data);

    /**
     * @brief Закрывает открытый файл и освобождает ресурсы
     */
    void closeFile();

    /**
     * @brief Возвращает путь к текущему открытому файлу
     * @return Строка с путем к файлу
     */
    std::string getFilePath() const;

    /**
     * @brief Вычисляет процент выполнения операции передачи файла
     * @param currentOffset Текущая позиция в файле (в байтах)
     * @param totalSize Общий размер файла (в байтах)
     * @return Процент выполнения операции (от 0 до 100)
     */
    float calculateProgress(uint64_t currentOffset, uint64_t totalSize) const;

private:
    std::string filePath_;    ///< Путь к текущему открытому файлу
    std::fstream file_;       ///< Поток для работы с файлом
    std::mutex fileMutex_;    ///< Мьютекс для обеспечения потокобезопасности операций с файлом
    bool isReading_;          ///< Флаг, указывающий, открыт ли файл для чтения
};

} // namespace ft

#endif // FILE_HANDLER_H
