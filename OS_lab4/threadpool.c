#include <pthread.h>
#include <semaphore.h>
#include <stdlib.h>
#include <stdio.h>
#include <locale.h>
#include "threadpool.h"

#define NUMBER_OF_THREADS 3  // Количество рабочих потоков в пуле
#define MAX_QUEUE_SIZE 100   // Максимальный размер очереди задач

// Глобальные переменные состояния пула
static pthread_t threads[NUMBER_OF_THREADS];   // Массив идентификаторов потоков
static task* queue_head = NULL;                // Указатель на начало очереди (FIFO)
static task* queue_tail = NULL;                // Указатель на конец очереди
static int queue_size = 0;                     // Текущий размер очереди
static volatile int shutdown_flag = 0;         // Флаг завершения пула (volatile для многопоточности)
static pthread_mutex_t queue_mutex;            // Мьютекс для синхронизации доступа к очереди
static sem_t task_semaphore;                   // Семафор для оповещения о наличии задач

// Добавление задачи в очередь (не потокобезопасная, требует мьютекса)
static int enqueue(task* t) {
    if (t == NULL) {
        return 1;
    }

    t->next = NULL;

    if (queue_head == NULL) {
        queue_head = t;
        queue_tail = t;
    }
    else {
        queue_tail->next = t;
        queue_tail = t;
    }

    queue_size++;
    return 0;
}

// Извлечение задачи из очереди (не потокобезопасная, требует мьютекса)
static task* dequeue(void) {
    if (queue_head == NULL) {
        return NULL;
    }

    task* t = queue_head;
    queue_head = queue_head->next;

    if (queue_head == NULL) {
        queue_tail = NULL;
    }

    queue_size--;
    t->next = NULL;
    return t;
}

// Функция рабочего потока (выполняется каждым потоком в пуле)
static void* worker(void* param) {
    (void)param;  // Подавляем предупреждение о неиспользуемом параметре

    while (1) {
        // Ожидание доступной задачи (блокируется, если семафор = 0)
        sem_wait(&task_semaphore);   // Точка отмены - позволяет завершить ожидающий поток

        if (shutdown_flag) {
            return NULL;
        }

        // Захват мьютекса для безопасного доступа к очереди
        pthread_mutex_lock(&queue_mutex);

        task* t = dequeue();

        // Освобождение мьютекса
        pthread_mutex_unlock(&queue_mutex);

        if (t != NULL) {                // Если задача успешно получена
            if (t->function != NULL) {  // И указатель на функцию корректен
                t->function(t->data);   // Выполняем функцию с переданными данными
            }
            free(t);
        }
    }
    return NULL;
}

// Отправка задачи в пул (вызывается из клиентского кода)
int pool_submit(void (*somefunction)(void* p), void* p) {
    setlocale(LC_ALL, "Russian");

    if (somefunction == NULL) {
        printf("Ошибка: указатель на функцию равен NULL\n");
        return 1;
    }

    task* new_task = (task*)malloc(sizeof(task));
    if (new_task == NULL) {
        printf("Ошибка: не удалось выделить память для задачи\n");
        return 1;
    }

    new_task->function = somefunction;  // Сохраняем указатель на функцию
    new_task->data = p;                 // Сохраняем указатель на данные
    new_task->next = NULL;              // Обнуляем указатель на следующую задачу

    // Захват мьютекса перед доступом к очереди
    pthread_mutex_lock(&queue_mutex);

    // Проверка на переполнение очереди
    if (queue_size >= MAX_QUEUE_SIZE) {
        pthread_mutex_unlock(&queue_mutex);
        free(new_task);
        printf("Ошибка: очередь задач переполнена\n");
        return 1;
    }

    int result = enqueue(new_task);      // Добавляем задачу в очередь
    pthread_mutex_unlock(&queue_mutex);  // Освобождаем мьютекс

    if (result == 0) {
        // Увеличиваем семафор, уведомляя ожидающий поток о новой задаче
        sem_post(&task_semaphore);
        return 0;
    }
    else {
        free(new_task);
        return 1;
    }
}

// Инициализация пула потоков (вызывается из клиентского кода)
void pool_init(void) {
    setlocale(LC_ALL, "Russian");
    int i;

    // Инициализация мьютекса для синхронизации доступа к очереди
    pthread_mutex_init(&queue_mutex, NULL);

    // Инициализация семафора с начальным значением 0 (нет задач)
    sem_init(&task_semaphore, 0, 0);

    shutdown_flag = 0;   // Флаг завершения сброшен
    queue_size = 0;      // Очередь пуста
    queue_head = NULL;
    queue_tail = NULL;

    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        int result = pthread_create(&threads[i],  // Указатель на идентификатор потока
                                    NULL,         // Атрибуты потока (по умолчанию)
                                    worker,       // Функция, которую будет выполнять поток
                                    NULL);        // Аргумент функции (не используется)

        if (result != 0) {
            printf("Ошибка: не удалось создать поток %d\n", i);
        }
    }
    printf("Пул потоков инициализирован с %d потоками\n", NUMBER_OF_THREADS);
}

// Завершение работы пула потоков (вызывается из клиентского кода)
void pool_shutdown(void) {
    setlocale(LC_ALL, "Russian");
    int i;

    printf("Остановка пула потоков...\n");

    // Установка флага завершения (потоки увидят его при пробуждении)
    shutdown_flag = 1;

    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        sem_post(&task_semaphore);  // Увеличиваем семафор, пробуждая поток
    }

    for (i = 0; i < NUMBER_OF_THREADS; i++) {
        if (threads[i] != 0) {                    // Если поток был создан
            pthread_join(threads[i], NULL);       // Ждем завершения потока
        }
    }

    // Захват мьютекса для очистки очереди
    pthread_mutex_lock(&queue_mutex);
    
    // Освобождение памяти всех оставшихся задач в очереди
    task* current = queue_head;
    while (current != NULL) {
        task* next = current->next;
        
        // Освобождаем данные задачи, если они были выделены динамически
        if (current->data != NULL) {
            free(current->data);
        }
        free(current);
        current = next;
    }
    
    // Обнуляем указатели очереди
    queue_head = NULL;
    queue_tail = NULL;
    
    pthread_mutex_unlock(&queue_mutex);  // Освобождаем мьютекс

    sem_destroy(&task_semaphore);        // Уничтожаем семафор
    pthread_mutex_destroy(&queue_mutex); // Уничтожаем мьютекс

    printf("Остановка пула потоков завершена\n");
}