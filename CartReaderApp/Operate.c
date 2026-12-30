
#include <gd32f10x.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Common.h"
#include "Display.h"
#include "Operate.h"




/*********************************************************************
*
Keyboard

*/
void KeyBrdInit()
{
  //
  gpio_init(GPIOE, GPIO_MODE_IPU, GPIO_OSPEED_2MHZ, 0x3F/*GPIO_PIN_0|GPIO_PIN_1|GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_4|GPIO_PIN_5*/);
  gpio_init(GPIOB, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ, GPIO_PIN_1);//低电量获取
}

uint8_t keyState()
{
  //
  return GPIO_ISTAT(GPIOE)&(0x3F);
}


uint8_t checkButton()
{
  uint8_t keycode = keyState();
  delay(44);

  if(gpio_input_bit_get(GPIOB,GPIO_PIN_1) == RESET)
  {
    LED_RED_ON;
  }
  else
  {
    LED_RED_OFF;
  }


  if(keyState() != keycode)
  {
    return (~keycode)&0x3F;
  }
  else
  {
    return BTNNONE;
  }
}


void WaitOKBtn()
{
  //
  while(checkButton() != BTNOK)
  {
    //delay(88);    
  }
}



// Display a question box with selectable answers. Make sure default choice is in (0, num_answers]
unsigned char questionBox_OLED(char * question, const char* const answers[7], int num_answers, int default_choice, uint8_t rollselect, uint8_t clrSrc) 
{
  
  
  //clear the screen
  if(clrSrc > 0)OledClear();

  // change the rgb led to the start menu color
  //rgbLed(default_choice);

  // print menu
  OledShowString(0,0,question,8);
  char tanswer[21] = {0};
  for (unsigned char i = 0; i < num_answers; i++) {
    strncpy(tanswer,answers[i],20);
    OledShowString(6,i+1,tanswer,8);
  }

  // start with the default choice
  unsigned char choice = default_choice;
  unsigned char choice_ori = default_choice;

  // draw selection box
  OledShowChar(0,choice,'*',8);

  //unsigned long idleTime = millis();
  uint8_t currentColor = 0;

  //
  uint32_t scroll_tick = 0;
  uint8_t scroll_start = 0;


  // wait until user makes his choice
  while (1) 
  {
    // Attract Mode
    /*
    if (millis() - idleTime > 300000) {
      if ((millis() - idleTime) % 4000 == 0) {
        if (currentColor < 7) {
          currentColor++;
          if (currentColor == 1) {
            currentColor = 2; // skip red as that signifies an error to the user
          }
        }
        else {
          currentColor = 0;
        }
      }
      rgbLed(currentColor);
    }*/
    int b = checkButton();
    if(b==BTNNONE)
    {
      //
      scroll_tick = scroll_tick + 1;
      if((scroll_tick > 14) && (scroll_tick%3 == 1))
      {
        //
        if(OledShowString(6,choice,answers[choice - 1] + scroll_start,8) > 0)
        {
          scroll_start++;
        }
      }
    }
    else
    {
      printf("getKey-%d\n",b);
      scroll_tick = 0;
      scroll_start = 0;
    }
    
    if(b==BTNLEFT)
    {
      if(rollselect)
      {}
      else{
        //
        choice = MENU_PGUP;
        break;
      }
    }
    else
    if (b == BTNRIGHT)
    {
      if(rollselect)
      {}
      else{
        //
        choice = MENU_PGDN;
        break;
      }
    }
    else
    if (b == BTNUP)
    {
      //
      choice--;
      if(choice <= 0)
      {
        if(rollselect)
        {
          choice = num_answers;
        }
        else
        {
          //
          choice = MENU_UPUP;
          break;
        }
      }
    }
    else
    if (b == BTNDOWN)
    {
      //
      choice++;
      if(choice > num_answers)
      {
        if(rollselect)
        {
          choice = 1;
        }
        else
        {
          //
          choice = MENU_DOWNDOWN;
          break;
        }
      }
    }
    else
    if (b == BTNCANCEL)
    {
      //
      choice = MENU_CANCEL;
      break;
    }
    else 
    if (b == BTNOK) {
      //idleTime = millis();
      break;
    }
  
    //show menu selected
    if(choice != choice_ori)
    {
      //
      OledShowChar(0,choice_ori,' ',8);
      OledShowString(6,choice_ori,answers[choice_ori-1],8);
      OledShowChar(0,choice,'*',8);
      choice_ori=choice;
    }




  }

  // pass on user choice
  //setColor_RGB(0, 0, 0);
  return choice;
}



// Ask before the cart tests overwrite the cartridge. "Cancel" is the default.
boolean confirmCartTest()
{
  static const char* const options[] = {"Cancel", "Overwrite cart"};
  boolean bret = questionBox_OLED("ERASES SAVE AND ROM!", options, 2, 1, 1, 1) == 2;
  OledClear();
  return bret;
}


uint8_t my_mkdir(char * dir)
{
  //
  uint8_t bret = false;
  bool opendir_err = 0;
  char SonPath[10][30]; //最多10层，每层最多30字符
  char RootPath[128];   //最低已存在路径
  memset(SonPath, '\0', sizeof(SonPath)); //初始化
  strcpy(RootPath, dir);
  uint8_t num = 0;           // 剔除的次数
  DIR W_Ddir;


  do                      //遍历寻找文件夹
  {
    char *dot = strrchr(RootPath, '\\');   //剔除一层
    if(dot == NULL)dot = strrchr(RootPath, '/');
    if(dot == NULL)
    {
      if(RootPath[0]){dot = RootPath;}
      else break;
    }

    strcpy(SonPath[num], dot);
    FRESULT W_Dresult = f_opendir(&W_Ddir, RootPath); //检测文件夹
    if(W_Dresult == FR_OK)
    {
            printf("Exist[%s]\r\n",RootPath);
            f_closedir(&W_Ddir);
            break;
    }
    else
    {
            printf("Err - %d[%s]\r\n",W_Dresult, RootPath);
            if(W_Dresult == FR_NO_PATH)
            {
                    opendir_err = 1;
                    num ++;
                    SonPath[num][0] = 0;
                    dot[0] = 0x00;
            }
            else return bret;
    }
  }
  while(1);


  if(opendir_err == 1)
  {
    //遍历创建文件夹
    opendir_err = 0;
    for(int i=0;i<num;i++)
    {
            strcat(RootPath, SonPath[num-i-1]);
            FRESULT W_Dresult = f_mkdir(RootPath);
            if(W_Dresult == FR_OK) { printf(">> Mk dir OK[%s]\r\n", RootPath); bret = true;}
            else printf(">> Err - %d [%s]\r\n",W_Dresult, RootPath);
    }
  }
  else bret = true;

  //
  return  bret;
}


/******************************************
  Filebrowser Module
*****************************************/
#define BROWSER_ROWS 7

// Only the visible page is kept in memory
static char browserNames[BROWSER_ROWS][FF_MAX_LFN + 1];
static boolean browserIsDir[BROWSER_ROWS];

// Read one page of a directory, returns the number of entries or -1 on an error
static int readBrowserPage(const char * path, int page, boolean * hasMore)
{
  DIR tdir;
  FILINFO finfo;
  FRESULT fret;
  int index = 0;
  int count = 0;

  *hasMore = false;
  if (f_opendir(&tdir,path) != FR_OK) return -1;

  while ((fret = f_readdir(&tdir,&finfo)) == FR_OK && finfo.fname[0])
  {
    // Skip the previous pages
    if (index++ < page * BROWSER_ROWS) continue;

    if (count == BROWSER_ROWS)
    {
      *hasMore = true;
      break;
    }
    strncpy(browserNames[count],finfo.fname,FF_MAX_LFN);
    browserNames[count][FF_MAX_LFN] = 0;
    browserIsDir[count] = (finfo.fattrib & AM_DIR) != 0;
    count++;
  }
  f_closedir(&tdir);
  return (fret == FR_OK) ? count : -1;
}

// Append a name to filePath, returns false if it is too long
static boolean appendToFilePath(const char * name)
{
  size_t len = strlen(filePath);
  boolean slash = (len == 0 || filePath[len - 1] != '/');

  if (len + slash + strlen(name) >= sizeof(filePath)) return false;
  if (slash) strcat(filePath,"/");
  strcat(filePath,name);
  return true;
}

// Let the user choose a file and store it in filePath
// Returns false if the user cancels in the start directory
boolean fileBrowser(char * start_dir , const char * browserTitle) 
{
  const char* answers[BROWSER_ROWS];
  int page = 0;
  uint8_t default_select = 1;

  for (int i = 0; i < BROWSER_ROWS; i++) answers[i] = browserNames[i];

  strncpy(filePath,start_dir,sizeof(filePath) - 1);
  filePath[sizeof(filePath) - 1] = 0;

  while (1)
  {
    boolean hasMore;
    int count = readBrowserPage(filePath,page,&hasMore);
    if (count < 0)
    {
      OledClear();
      print_Error("SD Error", true);
    }

    // The menu needs at least one entry
    boolean empty = (count == 0);
    if (empty)
    {
      strcpy(browserNames[0],"(empty, go back)");
      count = 1;
    }

    uint8_t mret = questionBox_OLED((char *)browserTitle,answers,count,default_select,0,1);
    default_select = 1;
    if (empty && mret == MENU_1) mret = MENU_CANCEL;

    switch (mret)
    {
      case MENU_CANCEL:
      {
        if (strcmp(filePath,start_dir) == 0) return false;

        // One directory up
        char * slash = strrchr(filePath,'/');
        if (slash == filePath || slash == NULL) strcpy(filePath,"/");
        else *slash = 0;
        page = 0;
      }
      break;

      case MENU_PGUP:
      case MENU_UPUP:
        if (page > 0) page--;
        break;

      case MENU_PGDN:
      case MENU_DOWNDOWN:
        if (hasMore) page++;
        else default_select = count;
        break;

      default:
        if (mret < MENU_1 || mret > count) break;
        if (!appendToFilePath(browserNames[mret - 1]))
        {
          print_Error("Path is too long!", false);
          delay(2000);
          break;
        }
        if (!browserIsDir[mret - 1]) return true;
        page = 0;
        break;
    }
  }
}
