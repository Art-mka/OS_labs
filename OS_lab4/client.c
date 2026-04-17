#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <locale.h>
#include "threadpool.h"

typedef struct data {
    int a;      // Первый аргумент
    int b;      // Второй аргумент
    int id;     // Идентификатор задачи
} data_t;

// Функция сложения
void add(void* param) {
    data_t* temp = (data_t*)param;  // Преобразуем void* в указатель на структуру

    if (temp != NULL) {  // Проверка на корректность указателя
        printf("[Задача %d] Поток %lu: %d + %d = %d\n",
            temp->id,
            (unsigned long)pthread_self(),  // ID потока, выполняющего задачу
            temp->a,
            temp->b,
            temp->a + temp->b);
    }
    usleep(100000);
}

// Функция умножения
void multiply(void* param) {
    data_t* temp = (data_t*)param;

    if (temp != NULL) {
        printf("[Задача %d] Поток %lu: %d * %d = %d\n",
            temp->id,
            (unsigned long)pthread_self(),
            temp->a,
            temp->b,
            temp->a * temp->b);
    }
    usleep(100000);
}

int main(void) {
    int i;
    data_t* work = NULL;  // Указатель на данные для задач
    setlocale(LC_ALL, "Russian");
    
    printf("=== Тестирование пула потоков ===\n\n");

    // Инициализация пула (создание потоков, очереди, синхронизации)
    pool_init();

    printf("Отправка 5 задач на сложение...\n");
    for (i = 1; i <= 5; i++) {
        work = (data_t*)malloc(sizeof(data_t));
        if (work == NULL) {
            printf("  Не удалось выделить память для задачи %d\n", i);
            continue;
        }

        // Заполнение данных задачи
        work->a = i;
        work->b = i * 10;
        work->id = i;

        // Отправка задачи в пул
        if (pool_submit(&add, work) == 0) {
            printf("  Задача %d успешно отправлена\n", i);
        }
        else {
            printf("  Не удалось отправить задачу %d\n", i);
            free(work);
        }
    }

    usleep(1000000);

    printf("\nОтправка 3 задач на умножение...\n");
    for (i = 6; i <= 8; i++) {
        work = (data_t*)malloc(sizeof(data_t));
        if (work == NULL) {
            printf("  Не удалось выделить память для задачи %d\n", i);
            continue;
        }

        work->a = i;
        work->b = i * 2;
        work->id = i;

        if (pool_submit(&multiply, work) == 0) {
            printf("  Задача %d успешно отправлена\n", i);
        }
        else {
            printf("  Не удалось отправить задачу %d\n", i);
            free(work);
        }
    }

    printf("\nОжидание выполнения задач...\n");
    usleep(2000000);

    // Завершение работы пула (остановка потоков и очистка)
    pool_shutdown();

    printf("\nПрограмма успешно завершена.\n");
    return 0;
}