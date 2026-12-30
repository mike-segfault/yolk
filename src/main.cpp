//serial in, screen and serial out
#include <Arduino.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include "board.h"

TFT_eSPI tft;

//screen terminal
const int CW = 6, CH = 8; //font cell size
const int MAX_COLS = 53, MAX_ROWS = 30; //320/6, 240/8
char screen[MAX_ROWS][MAX_COLS + 1]; //text buffer
int cols, rows, curRow = 0, curCol = 0;

void drawRow(int r) {
  tft.setCursor(0, r * CH);
  tft.print(screen[r]);
}

void newLine() {
  curCol = 0;
  if (++curRow < rows) return;
  //shortcut: full redraw, use hardware scroll if slow
  memmove(screen[0], screen[1], (rows - 1) * sizeof screen[0]);
  memset(screen[rows - 1], ' ', cols);
  curRow = rows - 1;
  for (int r = 0; r < rows; r++) drawRow(r);
}

void putChar(char c) {
  Serial.write(c);
  if (c == '\r') return;
  if (c == '\n') { newLine(); return; }
  if (c == '\b') {
    if (curCol == 0 && curRow > 0) { curRow--; curCol = cols; } //undo line wrap
    if (curCol > 0) { screen[curRow][--curCol] = ' '; drawRow(curRow); }
    return;
  }
  if (curCol >= cols) newLine();
  screen[curRow][curCol] = c;
  tft.drawChar(c, curCol * CW, curRow * CH, 1);
  curCol++;
}

void out(const char *s) { while (*s) putChar(*s++); }

void outf(const char *fmt, ...) {
  char buf[96];
  va_list a;
  va_start(a, fmt);
  vsnprintf(buf, sizeof buf, fmt, a);
  va_end(a);
  out(buf);
}

void clearScreen() {
  for (int r = 0; r < MAX_ROWS; r++) { memset(screen[r], ' ', cols); screen[r][cols] = 0; }
  curRow = curCol = 0;
  tft.fillScreen(TFT_BLACK);
}

//commands
void cmdHelp(char *);
void cmdInfo(char *) {
  outf("Chip   : %s rev %d, %d cores, %d MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
       ESP.getChipCores(), ESP.getCpuFreqMHz());
  outf("Flash  : %u KB\n", ESP.getFlashChipSize() / 1024);
  outf("Sketch : %u KB used, %u KB free\n", ESP.getSketchSize() / 1024, ESP.getFreeSketchSpace() / 1024);
}
void cmdMem(char *) {
  outf("Heap free: %u, min free: %u, largest block: %u bytes\n",
       ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap());
}
void cmdUptime(char *) {
  uint32_t s = millis() / 1000;
  outf("Up %u d %02u:%02u:%02u\n", s / 86400, (s / 3600) % 24, (s / 60) % 60, s % 60);
}
void cmdClear(char *) { clearScreen(); }
void cmdEcho(char *arg) { out(arg); out("\n"); }
//backlight 0-255
void cmdBright(char *arg) {
  if (!*arg) { out("Usage: bright 0-255\n"); return; }
  analogWrite(TFT_BL, constrain(atoi(arg), 0, 255));
}
//mounts per command for card swaps, caller must unmount
File openSD(const char *arg) {
  if (!SD.begin(SD_CS)) { out("No SD card (FAT32 needed)\n"); return File(); }
  File f = SD.open(*arg == '/' ? String(arg) : "/" + String(arg));
  if (!f) out("Not found\n");
  return f;
}
void cmdLs(char *arg) {
  File dir = openSD(arg);
  if (dir && !dir.isDirectory()) out("Not a directory\n");
  else if (dir)
    while (File f = dir.openNextFile()) {
      if (f.isDirectory()) out("     <dir> ");
      else outf("%10u ", (unsigned)f.size());
      out(f.name()); out("\n");
    }
  dir.close();
  SD.end();
}
void cmdCat(char *arg) {
  if (!*arg) { out("Usage: cat <file>\n"); return; }
  File f = openSD(arg);
  if (f && f.isDirectory()) out("Is a directory\n");
  else if (f) {
    while (f.available() && Serial.read() != 'q') {
      char c = f.read();
      if (c == '\r') continue;
      if (c == '\t') c = ' ';
      putChar(c == '\n' || (c >= ' ' && c < 127) ? c : '.'); //hide control bytes
    }
    out("\n");
  }
  f.close();
  SD.end();
}
void cmdReboot(char *) { out("Rebooting...\n"); delay(200); ESP.restart(); }

struct Cmd { const char *name; void (*fn)(char *); const char *help; };
const Cmd cmds[] = {
  {"help",   cmdHelp,   "list commands"},
  {"info",   cmdInfo,   "chip and flash data"},
  {"mem",    cmdMem,    "free RAM"},
  {"uptime", cmdUptime, "time since start"},
  {"clear",  cmdClear,  "clear the screen"},
  {"echo",   cmdEcho,   "echo <text>"},
  {"bright", cmdBright, "bright 0-255 (backlight)"},
  {"ls",     cmdLs,     "ls [dir] (SD card)"},
  {"cat",    cmdCat,    "cat <file> (q stops)"},
  {"reboot", cmdReboot, "restart the ESP32"},
};
void cmdHelp(char *) {
  for (const Cmd &c : cmds) outf("  %-7s %s\n", c.name, c.help);
}

void run(char *line) {
  while (*line == ' ') line++;
  if (!*line) return;
  char *arg = strchr(line, ' ');
  if (arg) { *arg++ = 0; while (*arg == ' ') arg++; } else arg = line + strlen(line);
  for (const Cmd &c : cmds)
    if (!strcmp(line, c.name)) { c.fn(arg); return; }
  outf("Unknown command: %s (type help)\n", line);
}

//main
char line[64];
int len = 0;

void setup() {
  Serial.begin(115200);
  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  analogWrite(TFT_BL, 255);
  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setTextFont(1);
  cols = min(MAX_COLS, (int)tft.width() / CW);
  rows = min(MAX_ROWS, (int)tft.height() / CH);
  clearScreen();
  out("Yolk 0.1 - type help\n> ");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r' || c == '\n') {
      if (c == '\n' && len == 0) continue; //skip lf after cr
      out("\n");
      line[len] = 0;
      run(line);
      len = 0;
      out("> ");
    } else if ((c == '\b' || c == 127) && len > 0) {
      len--; out("\b \b");
    } else if (c >= ' ' && c < 127 && len < (int)sizeof line - 1) {
      line[len++] = c; putChar(c);
    }
  }
}
