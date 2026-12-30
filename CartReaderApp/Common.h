#ifndef _COMMON_H_
#define _COMMON_H_

#include <gd32f10x.h>
#include <stdio.h>
#include <stdlib.h>
#include "Display.h"
#include "Operate.h"
#include "fatfs/ff.h"



#define byte uint8_t
#define word uint16_t
#define boolean uint8_t
#define bool uint8_t
#define true (1)
#define false (0)


#define FILENAME_LENGTH 64
#define FILEPATH_LENGTH 256
#define FILEOPTS_LENGTH 20


extern int foldern;
extern char folder[64];
extern FATFS fs;

extern char fileName[FILENAME_LENGTH];
extern char filePath[FILEPATH_LENGTH];
extern byte currPage;
extern byte lastPage;
extern byte numPages;
extern boolean root;
extern boolean filebrowse;
extern bool errorLvl;
extern boolean ignoreError;
extern char flashid[5];
extern int manufacturerid;

// Variable to count errors
extern unsigned long writeErrors;


extern char romName[64];
extern unsigned long sramSize;
extern int romType;
extern byte saveType;
extern word romSize;
extern word numBanks;
extern char checksumStr[5];


//SD Card
extern byte sdBuffer[512];


int getSystick();
void SysClockInit();
void SysTick_Handler(void);
void delay(int n);
void checkTimeout(int startTick, unsigned timeoutMs);
void ResetSystem();
void SysClockFree();

void delayMicroseconds(uint16_t us);
boolean isNameChar(byte c);
int findHighestFolder(const char* basePath);
int findHighestFile(const char* path, const char* prefix, const char* ext);
boolean sdWrite(FIL* file, const void* data, UINT length);
void sdWriteError(FIL* file);
void sdClose(FIL* file);
boolean checkFileSize(const char* path, uint32_t minSize, uint32_t maxSize);
boolean createDumpFolder(const char* basePath);

#endif