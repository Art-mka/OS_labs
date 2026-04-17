#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>

#define PAGE_SIZE 256
#define PAGE_TABLE_SIZE 256
#define TLB_SIZE 16
#define PHYSICAL_MEMORY_SIZE 65536
#define NUM_FRAMES 256

// Структура для записи в TLB
typedef struct {
    int page_number;
    int frame_number;
    int valid;
} TLBEntry;

// Глобальные переменные состояния
char physical_memory[PHYSICAL_MEMORY_SIZE];  // Физическая память
int page_table[PAGE_TABLE_SIZE];             // Таблица страниц
int frame_table[PAGE_TABLE_SIZE];            // Таблица кадров (для отслеживания занятых кадров)
TLBEntry tlb[TLB_SIZE];                      // Буфер ассоциативной трансляции
int tlb_index = 0;                           // Индекс для FIFO в TLB
int next_free_frame = 0;                     // Следующий свободный кадр
int tlb_hits = 0;                            // Количество попаданий в TLB
int page_faults = 0;                         // Количество страничных ошибок
int total_addresses = 0;                     // Всего обработанных адресов

// Инициализация таблицы страниц и таблицы кадров
void init_page_table() {
    for (int i = 0; i < PAGE_TABLE_SIZE; i++) {
        page_table[i] = -1;   // -1 означает, что страница не загружена
        frame_table[i] = -1;  // -1 означает, что кадр не используется
    }
}

// Инициализация TLB
void init_tlb() {
    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].valid = 0;     // 0 означает, что запись недействительна
    }
}

// Поиск номера кадра в TLB по номеру страницы
int search_tlb(int page_number) {
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb_hits++;
            return tlb[i].frame_number;
        }
    }
    return -1;
}

// Обновление TLB с использованием алгоритма FIFO
void update_tlb(int page_number, int frame_number) {
    tlb[tlb_index].page_number = page_number;
    tlb[tlb_index].frame_number = frame_number;
    tlb[tlb_index].valid = 1;
    tlb_index = (tlb_index + 1) % TLB_SIZE;
}

// Загрузка страницы из файла BACKING_STORE.bin в физическую память
void load_page(int page_number, int frame_number) {
    FILE* backing_store = fopen("BACKING_STORE.bin", "rb");
    if (backing_store == NULL) {
        fprintf(stderr, "Ошибка: не удалось открыть файл BACKING_STORE.bin\n");
        exit(1);
    }

    // Перемещаем указатель на нужную страницу
    fseek(backing_store, page_number * PAGE_SIZE, SEEK_SET);
    // Читаем страницу из файла в физическую память
    fread(&physical_memory[frame_number * PAGE_SIZE], 1, PAGE_SIZE, backing_store);
    fclose(backing_store);
}

// Выделение нового свободного кадра в физической памяти
int allocate_frame() {
    if (next_free_frame >= NUM_FRAMES) {
        fprintf(stderr, "Ошибка: нет свободных кадров в физической памяти\n");
        exit(1);
    }
    return next_free_frame++;
}

// Обработка страничной ошибки
int handle_page_fault(int page_number) {
    int frame_number;

    if (frame_table[page_number] != -1) {
        frame_number = frame_table[page_number];
    }
    else {
        frame_number = allocate_frame();
        frame_table[page_number] = frame_number;
        load_page(page_number, frame_number);
    }

    page_table[page_number] = frame_number;
    page_faults++;

    return frame_number;
}

// Извлечение номера страницы и смещения из логического адреса
void extract_page_and_offset(int logical_address, int* page_number, int* offset) {
    logical_address = logical_address & 0xFFFF;
    *page_number = (logical_address >> 8) & 0xFF;  // Старшие 8 бит - номер страницы
    *offset = logical_address & 0xFF;              // Младшие 8 бит - смещение
}

// Трансляция логического адреса в физический
int translate_address(int logical_address) {
    int page_number, offset;
    int frame_number;

    extract_page_and_offset(logical_address, &page_number, &offset);

    frame_number = search_tlb(page_number);

    if (frame_number == -1) {
        if (page_table[page_number] == -1) {
            frame_number = handle_page_fault(page_number);
        }
        else {
            frame_number = page_table[page_number];
        }

        update_tlb(page_number, frame_number);
    }

    // Вычисляем физический адрес
    return frame_number * PAGE_SIZE + offset;
}

int main(int argc, char* argv[]) {
    setlocale(LC_ALL, "Russian");
    
    if (argc != 2) {
        fprintf(stderr, "Использование: %s addresses.txt\n", argv[0]);
        return 1;
    }

    init_page_table();
    init_tlb();

    FILE* address_file = fopen(argv[1], "r");
    if (address_file == NULL) {
        fprintf(stderr, "Ошибка: не удалось открыть файл %s\n", argv[1]);
        return 1;
    }

    int logical_address;
    while (fscanf(address_file, "%d", &logical_address) != EOF) {  // Пока есть адреса
        total_addresses++;

        int physical_address = translate_address(logical_address);
        signed char value = physical_memory[physical_address];

        printf("Virtual address: %d Physical address: %d Value: %d\n",
            logical_address, physical_address, value);
    }

    fclose(address_file);

    printf("\n=== Статистика ===\n");
    printf("Всего адресов: %d\n", total_addresses);
    printf("Страничных ошибок: %d\n", page_faults);
    printf("Частота страничных ошибок: %.2f%%\n", (float)page_faults / total_addresses * 100);
    printf("Попаданий в TLB: %d\n", tlb_hits);
    printf("Частота попаданий в TLB: %.2f%%\n", (float)tlb_hits / total_addresses * 100);

    return 0;
}