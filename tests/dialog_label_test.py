"""Exercise the actual supplementary renderer with actual mutating word wrap."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()


def function(signature):
    start = source.index(signature + '\n{')
    end = source.index('\n}\n', start) + 3
    return source[start:end]


prelude = r'''
#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
struct Rect { int left, top, right, bottom; };
static Rect _replyRect;
static int _gd_replyWin = 1, gGameDialogReplyWindow = 1;
static unsigned char pixels[379 * 100], _colorTable[32768];
static int lines, copies, shows, refreshes;
int debugPrint(const char*, ...) { return 0; }
int fontGetStringWidth(const char* text) { return std::strlen(text) * 32; }
int fontGetLineHeight() { return 9; }
void fontDrawText(unsigned char* dest, const char* text, int width, int pitch, int) {
    assert(dest >= pixels && dest < pixels + sizeof(pixels));
    assert(fontGetStringWidth(text) <= width && pitch == 379);
    lines++;
}
void _demo_copy_title(int) { copies++; }
unsigned char* windowGetBuffer(int) { return pixels; }
void windowShow(int) { shows++; }
void windowRefresh(int) { refreshes++; }
int gameDialogDrawText(unsigned char*, Rect*, char*, int*, int, int, int, int);
static int text_to_rect_wrapped(unsigned char* buffer, Rect* rect, char* text, int* offset, int height, int pitch, int color) {
    return gameDialogDrawText(buffer, rect, text, offset, height, pitch, color, 1);
}
'''
ending = r'''
int main() {
    for (const char* label : { "BACK TO TALK - A", "SORT: WEIGHT", "OFFER TRADE - A",
            "\xC2\xC5\xD0\xCD\xD3\xD2\xDC\xD1\xDF \xCA \xD0\xC0\xC7\xC3\xCE\xC2\xCE\xD0\xD3 - A" }) {
        std::string before(label);
        int previous = lines;
        gameDialogRenderSupplementaryMessage(const_cast<char*>(label));
        assert(before == label && lines > previous);
    }
    assert(lines > 4 && copies == 4 && shows == 4 && refreshes == 4);
    _gd_replyWin = -1;
    gameDialogRenderSupplementaryMessage(const_cast<char*>("unused"));
    assert(copies == 4);
    puts("dialog labels: actual word wrap, read-only EN/RU strings, wide fonts and missing-window guard passed");
}
'''
Path(sys.argv[2]).write_text(prelude
    + function('int gameDialogDrawText(unsigned char* buffer, Rect* rect, char* string, int* a4, int height, int pitch, int color, int a7)')
    + function('void gameDialogRenderSupplementaryMessage(char* msg)') + ending)
