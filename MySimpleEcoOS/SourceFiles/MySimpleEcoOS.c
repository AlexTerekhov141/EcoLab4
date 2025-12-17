/*
 * <кодировка символов>
 *   Cyrillic (UTF-8 with signature) - Codepage 65001
 * </кодировка символов>
 *
 * <сводка>
 *   EcoVFB1
 * </сводка>
 *
 * <описание>
 *   Данный исходный файл является точкой входа
 * </описание>
 *
 * <автор>
 *   Copyright (c) 2018 Vladimir Bashev. All rights reserved.
 * </автор>
 *
 */

/* Eco OS */
#include "IEcoSystem1.h"
#include "IdEcoMemoryManager1.h"
#include "IdEcoMemoryManager1Lab.h"
#include "IEcoVirtualMemory1.h"
#include "IEcoTaskScheduler1.h"
#include "IdEcoTaskScheduler1Lab.h"
#include "IdEcoTimer1.h"
#include "IEcoSystemTimer1.h"
#include "IdEcoInterfaceBus1.h"
#include "IdEcoFileSystemManagement1.h"
#include "IEcoInterfaceBus1MemExt.h"
#include "IdEcoIPCCMailbox1.h"
#include "IdEcoVFB1.h"
#include "IEcoVBIOS1Video.h"
#include "IdEcoMutex1Lab.h"
#include "IdEcoSemaphore1Lab.h"

/* Начало свободного участка памяти */
extern char_t __heap_start__;

/* Указатель на интерфейс для работы c мьютекс */
IEcoMutex1* g_pIMutex = 0;
/* Указатель на интерфейс для работы c семафор */
IEcoSemaphore1* g_pISemaphore = 0;

/* Указатель на интерфейсы */
IEcoVBIOS1Video* g_pIVideo = 0;
IEcoSystemTimer1* g_pISysTimer = 0;
IEcoMemoryAllocator1* g_pIMem = 0;
IEcoMemoryManager1* g_pIMemMgr = 0;

/* Размеры визуализации */
#define HEAP_VIS_X       20
#define HEAP_VIS_Y       80
#define HEAP_VIS_WIDTH   600
#define HEAP_VIS_HEIGHT  40
#define BLOCK_HEIGHT     36

/* Структура блока */
#define MAX_DEMO_BLOCKS  16
typedef struct {
    void* ptr;
    uint32_t size;
    uint8_t color;
    char name;
    uint8_t active;
} DemoBlock;

DemoBlock g_DemoBlocks[MAX_DEMO_BLOCKS] = {0};
uint32_t g_HeapSize = 0x10000;
char_t* g_HeapStart = 0;

void delay(uint32_t count) {
    volatile uint32_t i;
    for (i = 0; i < count; i++) {
        asm volatile ("NOP\n\t" ::: "memory");
    }
}

void delayMs(uint32_t ms) {
    if (g_pISysTimer != 0) {
        uint64_t currentTime = g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer);
        uint64_t endTime = currentTime + (ms * 1000ul);
        while (g_pISysTimer->pVTbl->get_SingleTimerCounter(g_pISysTimer) < endTime) {
            asm volatile ("NOP\n\t" ::: "memory");
        }
    } else {
        delay(ms * 5000);
    }
}

/* Преобразование числа в строку */
void intToStr(uint32_t num, char_t* str) {
    int i = 0;
    int j;
    char_t temp[16];
    
    if (num == 0) {
        str[0] = '0';
        str[1] = '\0';
        return;
    }
    
    while (num > 0) {
        temp[i++] = '0' + (num % 10);
        num /= 10;
    }
    
    for (j = 0; j < i; j++) {
        str[j] = temp[i - 1 - j];
    }
    str[i] = '\0';
}

/* Вычисление позиции блока на экране */
uint16_t calcBlockX(void* ptr) {
    uint64_t offset = (uint64_t)ptr - (uint64_t)g_HeapStart;
    return HEAP_VIS_X + (uint16_t)((offset * HEAP_VIS_WIDTH) / g_HeapSize);
}

/* Вычисление ширины блока на экране */
uint16_t calcBlockWidth(uint32_t size) {
    uint16_t w = (uint16_t)((size * HEAP_VIS_WIDTH) / g_HeapSize);
    return (w < 4) ? 4 : w;
}


/* Вывод строки на заданную позицию */
void printAt(uint16_t col, uint16_t row, uint8_t color, char_t* str, uint16_t len) {
    g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, col, row, color, str, len);
}

/* Очистка строки */
void clearLine(uint16_t row) {
    char_t spaces[80];
    int i;
    for (i = 0; i < 79; i++) spaces[i] = ' ';
    spaces[79] = '\0';
    printAt(0, row, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, spaces, 79);
}

/* Вывод статистики */
void printStats(void) {
    ECOMEMORYMANAGER1STATUS status = {0};
    char_t buf[32];
    
    if (g_pIMemMgr != 0) {
        g_pIMemMgr->pVTbl->get_Status(g_pIMemMgr, &status);
    }
    
    clearLine(16);
    clearLine(17);
    clearLine(18);
    clearLine(19);
    
    printAt(2, 16, CHARACTER_ATTRIBUTE_FORE_COLOR_CYAN, "MEMORY STATISTICS", 17);
    
    printAt(2, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Total:  ", 8);
    intToStr(status.totalSize, buf);
    printAt(10, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, buf, 10);
    printAt(18, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, " bytes", 6);
    
    printAt(30, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Free:   ", 8);
    intToStr(status.freeSize, buf);
    printAt(38, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_GREEN, buf, 10);
    printAt(46, 17, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, " bytes", 6);
    
    printAt(2, 18, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Used:   ", 8);
    intToStr(status.totalSize - status.freeSize, buf);
    printAt(10, 18, CHARACTER_ATTRIBUTE_FORE_COLOR_RED, buf, 10);
    printAt(18, 18, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, " bytes", 6);
    
    printAt(30, 18, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Blocks: ", 8);
    intToStr(status.usedBlocks, buf);
    printAt(38, 18, CHARACTER_ATTRIBUTE_FORE_COLOR_MAGENTA, buf, 10);
}


/* Выделение памяти */
void* allocWithVis(uint32_t size, char name, uint8_t color) {
    void* ptr;
    int i;
    char_t buf[64];
    char_t sizeStr[16];
    char_t nameStr[2] = {name, '\0'};
    
    intToStr(size, sizeStr);
    
    clearLine(20);
    printAt(2, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_CYAN, "ALLOC Block ", 12);
    printAt(14, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, nameStr, 1);
    printAt(16, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_CYAN, " size=", 6);
    printAt(22, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, sizeStr, 8);

    ptr = g_pIMem->pVTbl->Alloc(g_pIMem, size);
    
    if (ptr != 0) {
        for (i = 0; i < MAX_DEMO_BLOCKS; i++) {
            if (!g_DemoBlocks[i].active) {
                g_DemoBlocks[i].ptr = ptr;
                g_DemoBlocks[i].size = size;
                g_DemoBlocks[i].color = color;
                g_DemoBlocks[i].name = name;
                g_DemoBlocks[i].active = 1;
                break;
            }
        }
        
        clearLine(22);
        printAt(2, 22, CHARACTER_ATTRIBUTE_FORE_COLOR_GREEN, "SUCCESS! Block allocated", 24);

        uint16_t bx = calcBlockX(ptr);
        uint16_t bw = calcBlockWidth(size);

        printStats();
    } else {
        clearLine(22);
        printAt(2, 22, CHARACTER_ATTRIBUTE_FORE_COLOR_RED, "FAILED! No suitable block found", 31);
    }
    
    delayMs(800);
    return ptr;
}

/* Освобождение памяти */
void freeWithVis(char name) {
    int i;
    char_t nameStr[2] = {name, '\0'};
    
    clearLine(20);
    printAt(2, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_MAGENTA, "FREE Block ", 11);
    printAt(13, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, nameStr, 1);
    
    for (i = 0; i < MAX_DEMO_BLOCKS; i++) {
        if (g_DemoBlocks[i].active && g_DemoBlocks[i].name == name) {
            uint16_t bx = calcBlockX(g_DemoBlocks[i].ptr);
            uint16_t bw = calcBlockWidth(g_DemoBlocks[i].size);

            g_pIMem->pVTbl->Free(g_pIMem, g_DemoBlocks[i].ptr);
            g_DemoBlocks[i].active = 0;
            g_DemoBlocks[i].ptr = 0;
            
            clearLine(22);
            printAt(2, 22, CHARACTER_ATTRIBUTE_FORE_COLOR_GREEN, "Block freed, memory coalesced", 29);

            printStats();
            break;
        }
    }
    
    delayMs(800);
}

/* Вывод блоков */
void printBlockLegend(void) {
    int i;
    int col = 2;
    char_t nameStr[2] = {0, '\0'};
    char_t sizeStr[16];

    clearLine(14);
    printAt(2, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_CYAN, "Blocks: ", 8);
    col = 10;

    for (i = 0; i < MAX_DEMO_BLOCKS; i++) {
        if (g_DemoBlocks[i].active) {
            nameStr[0] = g_DemoBlocks[i].name;
            printAt(col, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "[", 1);
            col++;
            g_pIVideo->pVTbl->WriteString(g_pIVideo, 0, 0, col, 14,CHARACTER_ATTRIBUTE_FORE_COLOR_RED,nameStr, 1);
            col++;
            printAt(col, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "]=", 2);
            col += 2;
            intToStr(g_DemoBlocks[i].size, sizeStr);
            printAt(col, 14, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, sizeStr, 6);
            col += 7;
        }
    }
}

/* Демонстрация Best Fit */
void runBestFitDemo(void) {

    clearLine(20);
    clearLine(21);
    clearLine(22);

    printAt(2, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, "STEP 1: Initial allocations", 27);
    delayMs(1500);

    /* Начальные выделения */
    allocWithVis(4000, 'A', CHARACTER_ATTRIBUTE_FORE_COLOR_RED);
    printBlockLegend();

    allocWithVis(8000, 'B', CHARACTER_ATTRIBUTE_FORE_COLOR_BLUE);
    printBlockLegend();

    allocWithVis(2000, 'C', CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW);
    printBlockLegend();

    allocWithVis(6000, 'D', CHARACTER_ATTRIBUTE_FORE_COLOR_MAGENTA);
    printBlockLegend();

    delayMs(2000);

    /* Освобождаем B и D */
    clearLine(20);
    printAt(2, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, "STEP 2: Free blocks B and D", 27);
    delayMs(1500);

    freeWithVis('B');
    printBlockLegend();

    freeWithVis('D');
    printBlockLegend();

    delayMs(2000);

    /* Демонстрация Best Fit */
    clearLine(20);
    printAt(2, 20, CHARACTER_ATTRIBUTE_FORE_COLOR_YELLOW, "STEP 3: Best Fit in action!", 27);
    delayMs(1000);

    clearLine(21);
    printAt(2, 21, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Free holes: [B]=8000, [D]=6000", 30);
    printAt(2, 22, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Request 5000 -> Best Fit picks D", 53);
    delayMs(3000);

    allocWithVis(5000, 'E', CHARACTER_ATTRIBUTE_FORE_COLOR_GREEN);
    printBlockLegend();

    delayMs(2000);

    clearLine(21);
    clearLine(22);
    printAt(2, 21, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Remaining free: [B]=8000", 24);
    printAt(2, 22, CHARACTER_ATTRIBUTE_FORE_COLOR_WHITTE, "Request 7000 -> Best Fit picks B (8000)", 39);
    delayMs(2500);

    allocWithVis(7000, 'F', CHARACTER_ATTRIBUTE_FORE_COLOR_BLUE);
    printBlockLegend();

}

/*
 *
 * <сводка>
 *   Функция EcoMain
 * </сводка>
 *
 * <описание>
 *   Функция EcoMain - точка входа
 * </описание>
 *
 */
int16_t EcoMain(IEcoUnknown* pIUnk) {
    int16_t result = -1;
    /* Указатель на системный интерфейс */
    IEcoSystem1* pISys = 0;
    /* Указатель на интерфейс работы с системной интерфейсной шиной */
    IEcoInterfaceBus1* pIBus = 0;
    /* Указатель на интерфейс работы с памятью */
    IEcoMemoryAllocator1* pIMem = 0;
    IEcoMemoryManager1* pIMemMgr = 0;
    IEcoInterfaceBus1MemExt* pIMemExt = 0;
    IEcoVirtualMemory1* pIVrtMem = 0;
    /* Указатель на интерфейс для работы с планировщиком */
    IEcoTaskScheduler1* pIScheduler = 0;
    /* Указатель на интерфейс для работы c буфером кадров видеоустройства */
    IEcoVFB1* pIVFB = 0;
    ECO_VFB_1_SCREEN_MODE xScreenMode = {0};
    IEcoVBIOS1Video* pIVideo = 0;
    /* Указатель на интерфейс для работы c системным таймером */
    IEcoSystemTimer1* pISysTimer = 0;
    /* Указатель на интерфейс для работы c таймером */
    IEcoTimer1* pITimer = 0;

    /* Создание экземпляра интерфейсной шины */
    result = GetIEcoComponentFactoryPtr_00000000000000000000000042757331->pVTbl->Alloc(GetIEcoComponentFactoryPtr_00000000000000000000000042757331, 0, 0, &IID_IEcoInterfaceBus1, (void **)&pIBus);
    /* Проверка */
    if (result != 0 && pIBus == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с памятью */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMemoryManager1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_0000000000000000000000004D656D31);
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMemoryManager1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_81589BFED0B84B1194524BEE623E1838);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с ящиком прошивки */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoIPCCMailbox1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_F10BC39A4F2143CF8A1E104650A2C302);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Запрос расширения интерфейсной шины */
    result = pIBus->pVTbl->QueryInterface(pIBus, &IID_IEcoInterfaceBus1MemExt, (void**)&pIMemExt);
    if (result == 0 && pIMemExt != 0) {
        /* Установка расширения менаджера памяти */
        //pIMemExt->pVTbl->set_Manager(pIMemExt, &CID_EcoMemoryManager1);
        pIMemExt->pVTbl->set_Manager(pIMemExt, &CID_EcoMemoryManager1Lab);
        /* Установка разрешения расширения пула */
        pIMemExt->pVTbl->set_ExpandPool(pIMemExt, 1);
    }

    /* Получение Memory Manager */
    pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoMemoryManager1Lab, 0, 
        &IID_IEcoMemoryManager1, (void**) &g_pIMemMgr);
    if (result != 0 || g_pIMemMgr == 0) {
        return result;
    }

    g_pIMemMgr->pVTbl->Init(g_pIMemMgr, &__heap_start__, g_HeapSize);

    /* Получение интерфейса аллокатора */
    result = g_pIMemMgr->pVTbl->QueryInterface(g_pIMemMgr, &IID_IEcoMemoryAllocator1, (void**)&g_pIMem);
    if (result != 0 || g_pIMem == 0) {
        goto Release;
    }

    /* Регистрация статического компонента для работы с VBF */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoVFB1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_939B1DCDB6404F7D9C072291AF252188);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с таймером */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoTimer1, (IEcoUnknown*)GetIEcoComponentFactoryPtr_8DB93F3DF5B947D4A67F7C100B569723);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение системного таймера */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoTimer1, 0, 
        &IID_IEcoSystemTimer1, (void**) &pISysTimer);
    if (result == 0 && pISysTimer != 0) {
        g_pISysTimer = pISysTimer;
    }

    /* Регистрация статического компонента для работы с мьютекс */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoMutex1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_2F48BBCBE4884CC08ECFC45990017215);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Регистрация статического компонента для работы с семафор */
    result = pIBus->pVTbl->RegisterComponent(pIBus, &CID_EcoSemaphore1Lab, (IEcoUnknown*)GetIEcoComponentFactoryPtr_0741985B8FD0476C867CAE177CD26E7C);
    /* Проверка */
    if (result != 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение интерфейса для работы с мьютекс */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoMutex1Lab, 0, &IID_IEcoMutex1, (void**) &g_pIMutex);
    /* Проверка */
    if (result != 0 || g_pIMutex == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    /* Получение интерфейса для работы с видео сервисами VBF */
    result = pIBus->pVTbl->QueryComponent(pIBus, &CID_EcoVFB1, 0, &IID_IEcoVFB1, (void**) &pIVFB);
    /* Проверка */
    if (result != 0 || pIVFB == 0) {
        /* Освобождение в случае ошибки */
        goto Release;
    }

    result = pIVFB->pVTbl->get_Mode(pIVFB, &xScreenMode);
    pIVFB->pVTbl->Create(pIVFB, 0, 0, xScreenMode.Width, xScreenMode.Height);
    result = pIVFB->pVTbl->QueryInterface(pIVFB, &IID_IEcoVBIOS1Video, (void**) &pIVideo);
    
    if (result != 0 || pIVideo == 0) {
        goto Release;
    }
    
    g_pIVideo = pIVideo;

    printStats();

    delayMs(2000);

    runBestFitDemo();

    /* Бесконечный цикл */
    while(1) {
        asm volatile ("NOP\n\t" ::: "memory");
    }

Release:
    if (pIBus != 0) {
        pIBus->pVTbl->Release(pIBus);
    }
    if (g_pIMem != 0) {
        g_pIMem->pVTbl->Release(g_pIMem);
    }
    if (pIVFB != 0) {
        pIVFB->pVTbl->Release(pIVFB);
    }
    if (pISys != 0) {
        pISys->pVTbl->Release(pISys);
    }

    return result;
}
