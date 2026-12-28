#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif

#include "proclaunch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#include <errno.h>
#endif

/* Пауза в миллисекундах */
static void sleep_ms(int ms)
{
#ifdef _WIN32
    Sleep(ms);
#else
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;

    while (nanosleep(&ts, &ts) == -1 && errno == EINTR) {
    }
#endif
}

/* Вывод результата теста */
static int report(const char *name, int success)
{
    printf("[%s] %s\n", success ? " OK " : "FAIL", name);

    return success;
}

/* Тест 1: фоновый запуск */
static int test_background(const char *self)
{
    const char *args[] = {
        self, "--child", "42", "1000", NULL
    };

    pl_process proc;
    int code = 0;
    int iterations = 0;

    if (pl_start(args, &proc) != 0) {
        return 0;
    }

    int result;

    while ((result = pl_poll(&proc, &code)) == 0) {
        iterations++;

        printf("Parent iteration: %d\n", iterations);

        sleep_ms(100);
    }

    if (result == -1) {
        pl_wait(&proc, &code);
        return 0;
    }

    printf("Child exit code: %d\n", code);

    return result == 1 && iterations > 3 && code == 42;
}

/* Тест 2: ожидание завершения */
static int test_wait(const char *self)
{
    const char *args[] = {
        self, "--child", "7", "300", NULL
    };

    pl_process proc;
    int code = 0;

    if (pl_start(args, &proc) != 0) {
        return 0;
    }

    if (pl_wait(&proc, &code) != 0) {
        return 0;
    }

    return code == 7;
}

/* Тест 3: передача аргументов */
static int test_arguments(const char *self)
{
    const char *args[] = {
        self,
        "--check-arg",
        "hello \"big\" world\\",
        "",
        NULL
    };

    pl_process proc;
    int code = 0;

    if (pl_start(args, &proc) != 0) {
        return 0;
    }

    if (pl_wait(&proc, &code) != 0) {
        return 0;
    }

    return code == 0;
}

/* Тест 4: несуществующая программа */
static int test_missing_program(void)
{
    const char *args[] = {
        "no_such_program_12345", NULL
    };

    pl_process proc;

    if (pl_start(args, &proc) == -1) {
        return 1;
    }

    int code;
    pl_wait(&proc, &code);

    return 0;
}

/* Тест 5: различия кодов завершения */
static int test_exit_code(const char *self)
{
    const char *args[] = {
        self, "--child", "300", "100", NULL
    };

    pl_process proc;
    int code = 0;

    if (pl_start(args, &proc) != 0) {
        return 0;
    }

    if (pl_wait(&proc, &code) != 0) {
        return 0;
    }

    printf("Received exit code: %d\n", code);

#ifdef _WIN32
    return code == 300;
#else
    return code == 44;
#endif
}

int main(int argc, char *argv[])
{
    /* Режим дочернего процесса */
    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        int code = atoi(argv[2]);
        int ms = atoi(argv[3]);

        if (ms < 0) {
            return 1;
        }

        sleep_ms(ms);

        return code;
    }

    /* Режим проверки аргументов */
    if (argc >= 2 && strcmp(argv[1], "--check-arg") == 0) {
        if (argc != 4) {
            return 1;
        }

        printf("Received argument: %s\n", argv[2]);

        if (strcmp(argv[2], "hello \"big\" world\\") != 0) {
            return 1;
        }

        if (strcmp(argv[3], "") != 0) {
            return 1;
        }

        return 0;
    }

    /* Основной режим: запуск тестов */
    const char *self = argv[0];
    int passed = 0;

    printf("=== Process Launch Tests ===\n\n");

    passed += report(
        "1. Background execution",
        test_background(self)
    );

    passed += report(
        "2. Wait for process",
        test_wait(self)
    );

    passed += report(
        "3. Command-line arguments",
        test_arguments(self)
    );

    passed += report(
        "4. Missing program",
        test_missing_program()
    );

    passed += report(
        "5. Exit code",
        test_exit_code(self)
    );

    printf("\nPassed: %d/5\n", passed);

    return passed == 5 ? 0 : 1;
}