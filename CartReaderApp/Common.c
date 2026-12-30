#include "Common.h"




//SD Card
FIL myDir;
FIL myFile;
// Array that holds the data
FATFS fs;
byte sdBuffer[512];


//remember folder number to create a new folder for every save
int foldern;
char folder[64];

// File browser
char fileName[FILENAME_LENGTH];
char filePath[FILEPATH_LENGTH];
byte currPage;
byte lastPage;
byte numPages;
boolean root = 0;


// Common
char romName[64];
unsigned long sramSize = 0;
int romType = 0;
int manufacturerid = 0;
byte saveType;
word romSize = 0;
word numBanks = 128;
char checksumStr[5];
bool errorLvl = 0;
boolean ignoreError = 0;
//
//
//String CRC1 = "";
//String CRC2 = "";
//
char flashid[5];
//char vendorID[5];
//
//unsigned long sramBase;
//unsigned long flashBanks;



// Variable to count errors
unsigned long writeErrors;

// Characters of the game title that are used for file and folder names
// '\\' is a path separator for FatFs
boolean isNameChar(byte c)
{
  return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'z' && c != '\\');
}

static char toUpper(char c)
{
  return (c >= 'a' && c <= 'z') ? c - 'a' + 'A' : c;
}

/**
 * Find the highest numbered folder in the given path
 * Example: If folders 0, 1, 3 exist in "GB/SAVE/GAME/", returns 3
 * Returns -1 if no folders found, -2 on an SD card error,
 * otherwise returns the highest folder number
 * Note: Generated with AI assistance (GitHub Copilot)
 */
int findHighestFolder(const char* basePath)
{
  DIR dir;
  FILINFO finfo;
  int maxFolder = -1;
  
  // Try to open the directory
  FRESULT res = f_opendir(&dir, basePath);
  if (res == FR_NO_PATH || res == FR_NO_FILE) {
    return -1;  // Directory doesn't exist yet
  }
  if (res != FR_OK) {
    return -2;  // Don't mistake a read error for an empty directory
  }
  
  // Read all entries in the directory
  while ((res = f_readdir(&dir, &finfo)) == FR_OK && finfo.fname[0]) {
    // Check if this is a directory
    if (finfo.fattrib & AM_DIR) {
      // Try to convert the folder name to a number
      int folderNum = 0;
      int validNumber = 1;
      
      // Parse folder name as a number
      for (int i = 0; finfo.fname[i] != '\0'; i++) {
        if (i < 8 && finfo.fname[i] >= '0' && finfo.fname[i] <= '9') {
          folderNum = folderNum * 10 + (finfo.fname[i] - '0');
        } else {
          validNumber = 0;
          break;
        }
      }
      
      // If it's a valid number and higher than current max, update max
      if (validNumber && folderNum > maxFolder) {
        maxFolder = folderNum;
      }
    }
  }
  
  f_closedir(&dir);
  return (res == FR_OK) ? maxFolder : -2;
}

/**
 * Find the highest number of files named <prefix><number><ext> in the given path
 * Example: "GBM0.bin" and "GBM4.bin" exist, prefix "GBM", ext ".bin": returns 4
 * Returns -1 if there is no such file, -2 on an SD card error
 */
int findHighestFile(const char* path, const char* prefix, const char* ext)
{
  DIR dir;
  FILINFO finfo;
  int maxFile = -1;

  FRESULT res = f_opendir(&dir, path);
  if (res == FR_NO_PATH || res == FR_NO_FILE) {
    return -1;
  }
  if (res != FR_OK) {
    return -2;
  }

  while ((res = f_readdir(&dir, &finfo)) == FR_OK && finfo.fname[0]) {
    const char* p = finfo.fname;
    const char* c = prefix;
    // FAT names are not case sensitive
    while (*c && toUpper(*p) == toUpper(*c)) { p++; c++; }
    if (*c) continue;

    int number = 0;
    int digits = 0;
    while (*p >= '0' && *p <= '9' && digits < 8) {
      number = number * 10 + (*p - '0');
      p++;
      digits++;
    }
    if (digits == 0) continue;

    c = ext;
    while (*c && toUpper(*p) == toUpper(*c)) { p++; c++; }
    if (*c == '\0' && *p == '\0' && number > maxFile) {
      maxFile = number;
    }
  }

  f_closedir(&dir);
  return (res == FR_OK) ? maxFile : -2;
}

/**
 * Write to a dump file. Returns false on an error and if the card is full
 */
boolean sdWrite(FIL* file, const void* data, UINT length)
{
  UINT written = 0;
  return f_write(file, data, length, &written) == FR_OK && written == length;
}

/**
 * Stop a dump after a write error, the file is not usable (restarts the device)
 */
void sdWriteError(FIL* file)
{
  f_close(file);
  print_Error("SD error/card full!", true);
}

/**
 * Close a dump file. The last data is written here, so this can fail as well
 */
void sdClose(FIL* file)
{
  if (f_close(file) != FR_OK) {
    print_Error("SD error/card full!", true);
  }
}

/**
 * Check that a file exists and has a usable size before a cartridge is erased or written
 * Shows an error and returns false if not
 */
boolean checkFileSize(const char* path, uint32_t minSize, uint32_t maxSize)
{
  FILINFO finfo;

  if (f_stat(path, &finfo) != FR_OK || (finfo.fattrib & AM_DIR)) {
    print_Error("Can't open file!", false);
    return false;
  }
  if (finfo.fsize < minSize) {
    print_Error("File is too small!", false);
    return false;
  }
  if (finfo.fsize > maxSize) {
    print_Error("File is too big!", false);
    return false;
  }
  return true;
}

/**
 * Create the next numbered folder below basePath (absolute path, e.g. "/GB/ROM/TETRIS")
 * and make it the current directory.
 * Sets the globals foldern and folder. Returns false on an SD card error.
 */
boolean createDumpFolder(const char* basePath)
{
  int highestFolder = findHighestFolder(basePath);
  if (highestFolder < -1) {
    return false;
  }

  foldern = highestFolder + 1;
  if (snprintf(folder, sizeof(folder), "%s/%d", basePath, foldern) >= (int)sizeof(folder)) {
    return false;
  }

  my_mkdir(folder);
  return f_chdir(folder) == FR_OK;
}

/*********************************************************************
*
System base parts

*/

static volatile int ticks = 0;

void SysClockInit()
{
  // Enable SysTick timer interrupt
  SysTick->LOAD = (SystemCoreClock / 1000) - 1;
  SysTick->VAL = 0;
  SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_TICKINT_Msk | SysTick_CTRL_ENABLE_Msk;
}

void SysTick_Handler(void) 
{
  ticks++;
}

int getSystick()
{
  return ticks;
}

void delay(int n) {
  unsigned endTicks = ticks + n;
  while (ticks < endTicks);
 
}

// Stop waiting for a cartridge that doesn't answer (restarts the device)
// startTick: value of getSystick() when the waiting started
void checkTimeout(int startTick, unsigned timeoutMs)
{
  if ((unsigned)ticks - (unsigned)startTick > timeoutMs)
  {
    print_Error("Cart timeout!", true);
  }
}

void ResetSystem()
{
  //
  __set_FAULTMASK(1);//关闭总中断
  NVIC_SystemReset();//请求单片机重启
}

void SysClockFree()
{
  // Disable SysTick interrupt
  SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk;
}


void delayMicroseconds(uint16_t us)
{
  //
  for(int i = 0;i<us;i++)
  {    
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
    __asm__("nop\n\t""nop\n\t""nop\n\t""nop\n\t""nop\n\t");
  }
}