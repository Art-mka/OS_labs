#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#include <unistd.h>

#define QUANTUM 10    // Размер кванта времени для RR (10 мс)
#define MAX_TASKS 100

typedef struct {
    char name[10];
    int priority;
    int burst;           // Полное время выполнения задачи
    int remaining;       // Оставшееся время выполнения
    int start_time;
    int finish_time;
    int active;          // Флаг: 1 - задача активна, 0 - завершена
} Task;

Task tasks[MAX_TASKS];
int task_count = 0;       // Количество загруженных задач
int current_time = 0;     // Текущее системное время

void add_task(char* name, int priority, int burst) {
    if (task_count >= MAX_TASKS) return;

    Task* t = &tasks[task_count++];

    strcpy(t->name, name);

    t->priority = priority;
    t->burst = burst;
    t->remaining = burst;
    t->start_time = -1;
    t->finish_time = 0;
    t->active = 1;
}

// Функция выполнения задачи в течение определенного кванта времени
void run_task(int index, int slice) {
    Task* t = &tasks[index];

    printf("Запуск задачи %s (приор %d) на %d мс (осталось %d)\n",
        t->name, t->priority, slice, t->remaining);

    if (t->start_time == -1)             // Если задача еще не запускалась
        t->start_time = current_time;    // Фиксируем время старта

    t->remaining -= slice;               // Уменьшаем оставшееся время
    current_time += slice;               // Увеличиваем текущее время

    if (t->remaining <= 0) {
        t->finish_time = current_time;
        t->active = 0;
        printf("--> Задача %s завершилась!\n", t->name);
    }
}

// Алгоритм FCFS (First Come First Served)
int find_task_fcfs() {
    for (int i = 0; i < task_count; i++)
        if (tasks[i].active) return i;
    return -1;
}

// Алгоритм SJF (Shortest Job First)
int find_task_sjf() {
    int best = -1;     // Индекс самой короткой задачи

    for (int i = 0; i < task_count; i++) {
        if (!tasks[i].active) continue;

        if (best == -1 || tasks[i].burst < tasks[best].burst)
            best = i;
    }
    return best;
}

// Алгоритм Priority
int find_task_priority() {
    int best = -1;    // Индекс задачи с max приоритетом

    for (int i = 0; i < task_count; i++) {
        if (!tasks[i].active) continue;

        if (best == -1 || tasks[i].priority > tasks[best].priority)
            best = i;
    }
    return best;
}

// Алгоритм Round Robin
int find_task_rr(int last) {
    if (task_count == 0) return -1;

    for (int i = last + 1; i < task_count; i++)
        if (tasks[i].active) return i;

    for (int i = 0; i <= last; i++)
        if (tasks[i].active) return i;

    return -1;
}

// Алгоритм Priority RR
int find_task_priority_rr(int last) {
    int max_priority = -1;    // Максимальный приоритет среди активных

    for (int i = 0; i < task_count; i++) {
        if (tasks[i].active && tasks[i].priority > max_priority)
            max_priority = tasks[i].priority;
    }

    if (max_priority == -1) return -1;

    for (int i = last + 1; i < task_count; i++)
        if (tasks[i].active && tasks[i].priority == max_priority)
            return i;

    for (int i = 0; i <= last; i++)
        if (tasks[i].active && tasks[i].priority == max_priority)
            return i;

    return -1;
}

// Функция чтения задач из файла
void read_tasks() {
    FILE* f = fopen("schedule.txt", "r"); 
    if (!f) {
        printf("Ошибка: файл schedule.txt не найден!\n");
        exit(1);
    }

    char line[100], name[10];
    int priority, burst;

    printf("Загружены задачи из файла schedule.txt:\n");
    printf("----------------------------------------\n");

    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;    // Удаляем символы \r и \n в конце

        if (strlen(line) > 0 && sscanf(line, "%[^,], %d, %d", name, &priority, &burst) == 3) {
            add_task(name, priority, burst);
            printf("  %s\n", line);
        }
    }
    printf("\nВсего задач: %d\n", task_count);
    fclose(f);
}

// Функция сброса состояния задач для нового запуска
void reset_tasks() {
    for (int i = 0; i < task_count; i++) {
        tasks[i].remaining = tasks[i].burst;   // Восстанавливаем оставшееся время
        tasks[i].start_time = -1;              // Сбрасываем время старта
        tasks[i].finish_time = 0;              // Сбрасываем время завершения
        tasks[i].active = 1;                   // Все задачи снова активны
    }
    current_time = 0;
}

// Функция планирования
void schedule(int algo) {
    char* algos[] = { "", "FCFS", "SJF", "PRIORITY", "ROUND ROBIN", "PRIORITY RR" };

    printf("\n========================================\n");
    printf("Планировщик: %s\n", algos[algo]);
    printf("========================================\n\n");

    int completed = 0;       // Счетчик завершенных задач
    int last_task = -1;     // Индекс последней запущенной задачи (для RR)
    int safety = 0;        // Счетчик для защиты от бесконечного цикла

    while (completed < task_count && safety++ < 10000) {
        int task = -1;

        switch (algo) {
        case 1: task = find_task_fcfs(); break;
        case 2: task = find_task_sjf(); break;
        case 3: task = find_task_priority(); break;
        case 4: task = find_task_rr(last_task); break;
        case 5: task = find_task_priority_rr(last_task); break;
        }

        if (task == -1) break;

        if (algo >= 4) {    // Для алгоритмов с квантованием времени (RR и Priority RR)
            int slice = (tasks[task].remaining < QUANTUM) ? tasks[task].remaining : QUANTUM;
            run_task(task, slice);
            last_task = task;
            if (!tasks[task].active) completed++;
        }
        else {    // Для алгоритмов без квантования (FCFS, SJF, Priority)
            run_task(task, tasks[task].remaining);
            tasks[task].active = 0;
            completed++;
        }
    }

    printf("\nОбщее время: %d мс\n", current_time);
}

int main() {
    setlocale(LC_ALL, "Russian");
    
    read_tasks();

    printf("\n----------------------------------------\n");
    printf("Выберите алгоритм:\n");
    printf("1 - FCFS (первый пришел - первый обслужен)\n");
    printf("2 - SJF (самая короткая задача первой)\n");
    printf("3 - Priority (по приоритету)\n");
    printf("4 - Round Robin (циклический, квант = 10 мс)\n");
    printf("5 - Priority RR (приоритетный циклический)\n");
    printf("Ваш выбор: ");

    char input[10];
    fgets(input, sizeof(input), stdin);
    int algo = atoi(input);    // Преобразуем в число

    if (algo >= 1 && algo <= 5) {
        reset_tasks();             // Сбрасываем состояние задач
        schedule(algo);            // Запускаем планировщик
    }
    else {
        printf("Неверный выбор!\n");
    }

    printf("\nПрограмма завершена. Нажмите Enter...");
    getchar();    // Ждем нажатия Enter
    return 0;
}