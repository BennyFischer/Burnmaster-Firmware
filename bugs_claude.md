# Bug list (found by Claude, code review of firmware 1.13)

Every bug has an ID. Every fix is one commit on the `bugfixes` branch whose message starts with that ID,
so `git log --grep "^A1:"` shows the change for bug A1.

Line numbers refer to the code before the fixes (commit `f5dbe4d`).

The fixes were compile-checked for Cortex-M3 only. Nothing here counts as proven until it was tested on the device.

## A. Naming and numbering of dumps

### A1 - GBA ROM dump number never increases

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:527`
- **Problem:** The folder number is still read from the internal flash counter, but since `c10d49a` nothing writes that counter. Every dump of a game uses the same folder (`-1` if the flash is erased) and overwrites the previous dump.
- **Fix:** New helper `createDumpFolder()` in `Common.c` finds the highest numbered folder on the SD card, creates the next one and changes into it. An SD read error is no longer mistaken for "no folder yet". The file is opened with `FA_CREATE_NEW`, so an existing dump can never be overwritten.

### A2 - Checksum check may look at an older dump

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:580`, `GB.c:577`
- **Problem:** After dumping, the check searches the highest numbered folder again instead of using the folder that was just written. The two can differ.
- **Fix:** The check uses the folder and file name set by the dump itself.

### A3 - Second GB ROM dump without restart overwrites folder 0

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:450-454`, also the save functions in `GB.c` and `GBA.c`
- **Problem:** The search uses the relative path `GB/ROM/<name>` before `f_chdir("/")`. After the first dump the current directory is the dump folder, so the search finds nothing and starts again at 0.
- **Fix:** All dump functions use `createDumpFolder()` with absolute paths and `FA_CREATE_NEW`.

### A4 - GB Memory dumps are always called GBM0

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBM.c:108`, `GBM.c:520`
- **Problem:** The code looks for numbered folders in `/NP`, but the dumps are files (`GBM0.bin`, `GBM0.map`). No folder is ever found, so file 0 is overwritten each time.
- **Fix:** New helper `findHighestFile()` looks for `GBM<number>.bin` / `.map`. Files are opened with `FA_CREATE_NEW`.

### A5 - Remains of the previous game name

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:268`, `GBA.c:481`
- **Problem:** `romName` is not cleared before a new title is read. `POKEMONR` followed by `TETRIS` gives `TETRISNR`.
- **Fix:** The buffer is cleared before the title is read.

### A6 - Only 9 characters of the GB title are used

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:268`
- **Problem:** Only 0x134-0x13C is read. Games whose titles start with the same 9 characters share one folder.
- **Fix:** The whole title is read (16 characters, 15 if byte 0x143 is the Game Boy Color flag), up to the first zero byte. Long folder names are wrapped on the display so that the number stays visible. Newer GBC games keep a 4 character game code directly behind the title; it becomes part of the name if the title fills its 11 characters.
- **Note:** Games with titles longer than 9 characters get a new folder. Old folders are left alone.

### A7 - Characters in titles that break the path

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:270`, `GBA.c:484`
- **Problem:** The filter lets `\` through, which FatFs treats as a path separator. An empty title produces the file name `.GB`.
- **Fix:** `\` is filtered out. If no usable character is left, GB uses `UNKNOWN` and GBA uses the cart ID, or `UNKNOWN`.

### A8 - "Flash Cart and Save" does not find the save

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:2046-2079`
- **Problem:** The search starts at the old flash counter, which is no longer written. It also searches by the name of the ROM file, while saves are stored by the title in the ROM header.
- **Fix:** Searches the SD card from the highest numbered folder downwards, first by header title, then by ROM file name.

### A9 - GBA game name shown in the wrong place

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:3078`, `GBA.c:509`
- **Problem:** x and y are swapped. The invalid row also ends up as an unrelated command for the display controller.
- **Fix:** Arguments swapped back.

## B. Data loss

### B1 - SD cards larger than 4 GB can be corrupted

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `fatfs/diskio.c:116-172`, `fatfs/sdcard.c`
- **Problem:** `sector * 512` is calculated with 32 bits and overflows at 4 GB. Accesses beyond that wrap around to the start of the card and can overwrite the file system.
- **Fix:** The byte address is 64 bits wide down to the point where the driver converts it into a block number.

### B2 - Writing a GBA flash save can delete it instead

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:1506`, `GBA.c:3491`, `GBA.c:3514`
- **Problem:** The chip is erased before the file is selected. The code then appends `fileName` to the already complete path. If anything was dumped before, the file cannot be opened and the save is gone.
- **Fix:** The file is selected and checked first, the chip is erased afterwards. The extra path handling is removed.

### B3 - Second half of a 128K flash save discards the first

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:1432`, `GBA.c:656`
- **Problem:** Bank 2 reopens the file with `FA_CREATE_ALWAYS`, which empties it. The first half only survives if FatFs happens to reuse the same clusters.
- **Fix:** The file is opened without truncating it when writing at a position other than 0.

### B4 - CartTest overwrites the save without a warning

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:1958`, `GBA.c:3145`
- **Problem:** Both cart tests write a test pattern to the cartridge RAM and flash. There is no confirmation.
- **Fix:** A confirmation is shown first, with "Cancel" as the default.

### B5 - GB Memory mapping erased before the file is checked

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBM.c:892`
- **Problem:** If the selected file cannot be used, the mapping has already been erased.
- **Fix:** The file must exist and be exactly 128 bytes long before anything is erased.

## C. Wrong success messages and bad dumps

### C1 - SD write errors are ignored

- **Status:** Fixed (not yet tested on hardware)
- **Where:** all `f_write` / `f_close` calls in `GB.c`, `GBA.c`, `GBM.c`
- **Problem:** A full card or a write error leaves a damaged file and still reports success.
- **Fix:** New helpers `sdWrite()` and `sdClose()` check the result. On an error the dump stops with a message.

### C2 - "Checksum matches" for GBA says nothing about the dump

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:570-622`, `GBA.c:3218`
- **Problem:** Only the header is checked. Cancelling the size menu creates an empty file that can still be reported as correct. Cart data from the previous cartridge is kept if the header is invalid.
- **Fix:** The whole file is compared with the cartridge, including its size. This makes a dump take noticeably longer. Cancelling the size menu cancels the dump. Cart data is reset before the header is read.

### C3 - Empty save after changing to a cart without SRAM

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:250`
- **Problem:** `lastByte` keeps the value of the previous cartridge.
- **Fix:** It is reset before the header is evaluated.

### C4 - 2 KB SRAM is never read or written

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:235`
- **Problem:** `sramBanks` stays 0 for this size. Reading creates an empty file, writing does nothing and reports "Verified OK".
- **Fix:** Size code 1 uses one bank.

### C5 - 8 MB GB ROMs are treated as 32 KB

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:224`, `GB.c:909`, `GB.c:1369`
- **Problem:** Size code 8 is unknown and falls back to 2 banks, for dumping as well as for flashing.
- **Fix:** 512 banks are supported, including the ninth bank bit of the MBC5. The 29F functions refuse such files because those chips are too small.

### C6 - Wrong banks in MBC1 ROMs of 1 MB and more

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:493`
- **Problem:** An MBC1 cannot map banks 0x20, 0x40 and 0x60 at 0x4000. It returns the following bank instead.
- **Fix:** These banks are read at 0x0000 in MBC1 mode 1.

### C7 - Save files that are too short are accepted

- **Status:** Fixed (not yet tested on hardware)
- **Where:** all save write functions
- **Problem:** The missing part is filled with old buffer contents and written to the cartridge.
- **Fix:** The file size is checked before anything is written. Larger files are still accepted, because emulators append clock data.

## D. Crashes and hangs

### D1 - File browser buffer overflow

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `Operate.c:306`, `Operate.c:369`
- **Problem:** More than 128 entries, or names of 100 characters and more, overwrite other memory.
- **Fix:** Only the visible page is kept in memory and all copies are limited. This also saves about 11 KB of RAM.

### D2 - File browser: empty folders and no way out

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `Operate.c:316`
- **Problem:** Empty folders lead to invalid memory accesses. The browser cannot be left without choosing a file.
- **Fix:** Empty folders show an entry that leads back. Cancel in the root folder leaves the browser, and all callers stop without changing the cartridge.

### D3 - "Read Mapping" overwrites the stack

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBM.c:86`
- **Problem:** Up to 400 characters are written into a 30 byte buffer.
- **Fix:** Each row is built separately and the number of rows is calculated from the number of bytes.

### D4 - Endless loops without a timeout

- **Status:** Fixed (not yet tested on hardware)
- **Where:** erase, program and EEPROM wait loops in `GB.c`, `GBA.c`, `GBM.c`
- **Problem:** With an unsuitable or badly connected cartridge the device hangs. In the EEPROM code, interrupts are disabled at that point. After a failed CFI detection the code goes on erasing.
- **Fix:** All these loops have a timeout with an error message. A failed CFI detection stops the operation.

### D5 - Inverted timeout condition when flashing GB carts

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GB.c:1610`, `GB.c:1868`
- **Problem:** The retry at 0x4000 is meant for bank 0, but is done for all other banks. They are then written to invalid addresses.
- **Fix:** Condition corrected. Bank 0 is retried at 0x4000, all other cases report an error.

### D6 - Blank screen if the SD card cannot be mounted

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `main.c:432-440`, `main.c:282`
- **Problem:** Mount errors stop the device without a message. Cards without FAT32 (for example exFAT) are not reported.
- **Fix:** A message is shown, and OK restarts the device.

## E. Chip detection

### E1 - Spansion flash chips are rejected or shown with a wrong size

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:1721-1740`, `GBA.c:2670-2689`
- **Problem:** IDs `217E` and `237E` are detected but not accepted afterwards. The S29GL512N check compares with the ID of the 128N. Sizes are 8 times too large (Mbit and MB mixed up).
- **Fix:** One helper decides for all steps, and the sizes are corrected. The S29GL-N chips share the ID `227E`, so the second ID word is used to tell the sizes apart.

### E2 - GBA saves can only be written to two flash chips

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:3485`, `GBA.c:3508`
- **Problem:** Only SST (`BFD4`) and Macronix 128K (`C209`) are accepted.
- **Fix:** Macronix 64K (`C21C`), Panasonic (`321B`) and Sanyo 128K (`6213`) are accepted as well. Erasing waits until the chip is done instead of a fixed 500 ms. Atmel (`1F3D`) is still refused because it needs a different write method.

### E3 - EEPROM saves use the wrong address line

- **Status:** Fixed (not yet tested on hardware)
- **Where:** `GBA.c:855`, `GBA.c:936`, `GBA.c:918`
- **Problem:** The EEPROM is selected by A23. According to the comments the code sets A23, but the pin it uses is A15 on this board. The wait loop after writing also never pulls RD low. Found by reading the code, not confirmed on a device.
- **Fix:** All address lines are driven high when the EEPROM is selected, and RD is used in the wait loop.
