#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <dirent.h>

#define MAX_LINE 1024
#define MAX_ARGS 64
#define MAX_PATH 4096

char shell_path[MAX_PATH];  // Путь к исполняемому файлу оболочки
int batch_mode = 0;         // Флаг пакетного режима (1 - да, 0 - нет)
FILE* batch_file = NULL;    // Указатель на файл с командами

// Вывод приглашения с текущим путём
void print_prompt() {
    char cwd[MAX_PATH];   // Буфер для текущего пути
    if (getcwd(cwd, sizeof(cwd))) {
        printf("%s> ", cwd);
    } else {
        printf("myshell> ");
    }
    fflush(stdout);
}

// Чтение строки
char* read_line() {
    char* line = malloc(MAX_LINE);
    FILE* input = batch_mode ? batch_file : stdin; // Выбрать способ ввода
    
    if (!fgets(line, MAX_LINE, input)) {
        free(line);
        return NULL;
    }
    
    line[strcspn(line, "\n")] = '\0';
    return line;
}

// Разбор строки на аргументы
int parse_line(char* line, char** args) {
    int argc = 0;
    char* token = strtok(line, " \t");       // Выделить первый токен
    
    while (token && argc < MAX_ARGS - 1) {   // Пока есть токены и не переполнен массив
        args[argc++] = token;
        token = strtok(NULL, " \t");
    }
    args[argc] = NULL;
    return argc;
}

// ВНУТРЕННИЕ КОМАНДЫ

// cd - смена каталога
int cmd_cd(char** args) {
    char cwd[MAX_PATH];  // Буфер для текущего пути
    
    if (!args[1]) {
        if (getcwd(cwd, sizeof(cwd)))
            printf("%s\n", cwd);
        }
        return 1;  // Вернуться в оболочку
    }
    
    if (chdir(args[1]) == 0) {
        if (getcwd(cwd, sizeof(cwd))) {
            setenv("PWD", cwd, 1);       // Обновить переменную окружения PWD
        }
    } else {
        perror("cd");
    }
    return 1;
}

// clr - очистка экрана
int cmd_clr() {
    printf("\033[2J\033[1;1H");  // ESC-последовательность очистки
    fflush(stdout);
    return 1;
}

// dir - содержимое каталога
int cmd_dir(char** args) {
    char* path = args[1] ? args[1] : ".";  // Путь: аргумент или текущий каталог
    DIR* dir = opendir(path);
    
    if (!dir) {
        perror("dir");
        return 1;
    }
    
    struct dirent* entry;                       // Структура для записи каталога
    while ((entry = readdir(dir)) != NULL) {    // Читать все записи каталога
        // Пропускаем . и ..
        if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
            printf("%s\n", entry->d_name);      // Вывести имя файла/каталога
        }
    }
    
    closedir(dir);
    return 1;
}

// environ - все переменные среды
int cmd_environ() {
    extern char** environ;                      // Внешний массив переменных окружения
    for (char** env = environ; *env; env++) {   // Перебрать все переменные
        printf("%s\n", *env);
    }
    return 1;
}

// echo - вывод текста
int cmd_echo(char** args) {
    for (int i = 1; args[i]; i++) {
        printf("%s%s", args[i], args[i+1] ? " " : "");
    }
    printf("\n");
    return 1;
}

// help - справка
int cmd_help() {
    printf("\n=== MYSHELL ===\n\n");
    printf("cd - сменить/показать каталог\n");
    printf("clr - очистить экран\n");
    printf("dir - показать содержимое каталога\n");
    printf("environ - показать переменные среды\n");
    printf("echo - вывести текст\n");
    printf("help - показать эту справку\n");
    printf("pause - приостановить работу\n");
    printf("quit - выйти из оболочки\n");
    printf("\nЛюбая другая команда запускается как внешняя программа\n\n");
    return 1;
}

// pause - пауза до нажатия Enter
int cmd_pause() {
    printf("Нажмите Enter...");
    fflush(stdout);
    while (getchar() != '\n');  // Ждать нажатия Enter
    return 1;
}

// quit - выход
int cmd_quit() {
    return 0;
}

// ЗАПУСК ВНЕШНИХ ПРОГРАММ
int external_cmd(char** args) {
    pid_t pid = fork();                    // Создать новый процесс
    
    if (pid == 0) {                        // Дочерний процесс
        setenv("parent", shell_path, 1);
        execvp(args[0], args);             // Заменить процесс программой
        perror("execvp");
        exit(1);
    } 
    else if (pid > 0) {                    // Родительский процесс
        wait(NULL);                        // Ждать завершения дочернего
    } 
    else {
        perror("fork");
    }
    
    return 1;
}

int main(int argc, char* argv[]) {
    getcwd(shell_path, MAX_PATH);         // Получить текущий каталог
    strcat(shell_path, "/myshell");       // Добавить имя программы
    setenv("shell", shell_path, 1);       // Установить переменную shell
    
    // Пакетный режим
    if (argc == 2) {
        batch_file = fopen(argv[1], "r");
        if (!batch_file) {
            fprintf(stderr, "myshell: ошибка открытия %s\n", argv[1]);
            return 1;
        }
        batch_mode = 1;  // Включить пакетный режим
    }
    
    char* line;
    char* args[MAX_ARGS];
    
    do { 
        if (!batch_mode) print_prompt();
        
        line = read_line();
        if (!line) break;
        
        if (parse_line(line, args) > 0) {
            if (strcmp(args[0], "cd") == 0) cmd_cd(args);
            else if (strcmp(args[0], "clr") == 0) cmd_clr();
            else if (strcmp(args[0], "dir") == 0) cmd_dir(args);
            else if (strcmp(args[0], "environ") == 0) cmd_environ();
            else if (strcmp(args[0], "echo") == 0) cmd_echo(args);
            else if (strcmp(args[0], "help") == 0) cmd_help();
            else if (strcmp(args[0], "pause") == 0) cmd_pause();
            else if (strcmp(args[0], "quit") == 0) {
                free(line);
                break;
            }
            else {
                external_cmd(args);  // Запустить внешнюю программу
            }
        }
        free(line);
    } while (1);
    
    if (batch_file) fclose(batch_file);   // Закрыть пакетный файл
    return 0;
}