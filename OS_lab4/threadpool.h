#ifndef THREADPOOL_H
#define THREADPOOL_H

#include <pthread.h>
#include <semaphore.h>

// Структура задачи
typedef struct task
{
    void (*function)(void* p);   // Указатель на функцию, которую выполнит поток
    void* data;                  // Данные, передаваемые в функцию
    struct task* next;           // Указатель на следующую задачу в очереди
} task;

// Объявления функций API пула потоков
void pool_init(void);     // Инициализация пула: создание потоков и очереди
int pool_submit(void (*somefunction)(void* p), void* p);     // Отправка задачи в пул
void pool_shutdown(void);     // Завершение пула: остановка потоков и очистка

#endif