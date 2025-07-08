#!/bin/bash

# Скрипт для генерации документации проекта с помощью Doxygen

# Проверка наличия Doxygen
if ! command -v doxygen &> /dev/null; then
    echo "Ошибка: Doxygen не установлен. Установите Doxygen для генерации документации."
    echo "Инструкции по установке: https://www.doxygen.nl/download.html"
    exit 1
fi

# Определение директорий проекта
PROJECT_DIR=$(pwd)
OUTPUT_DIR="$PROJECT_DIR/docs"

# Создание директории для документации, если она не существует
mkdir -p "$OUTPUT_DIR"

echo "Начало генерации документации..."

# Запуск Doxygen с конфигурационным файлом
doxygen Doxyfile

# Проверка результата выполнения Doxygen
if [ $? -eq 0 ]; then
    echo "Документация успешно сгенерирована в директории: $OUTPUT_DIR/html"
    echo "Для просмотра документации откройте файл $OUTPUT_DIR/html/index.html в веб-браузере"
else
    echo "Ошибка при генерации документации. Проверьте конфигурационный файл Doxyfile."
    exit 1
fi

# Установка прав доступа для запуска скрипта
chmod +x generate_docs.sh

exit 0