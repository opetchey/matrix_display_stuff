"""Run the sketch's Halloween functions with a fake panel and clock.

Requires Python 3 and a C++ compiler; does not connect to the board.
"""
from pathlib import Path
import re
import subprocess
import tempfile

sketch = Path(__file__).resolve().parents[1] / "internet_clock/internet_clock.ino"
source = sketch.read_text()


def function(name):
    match = re.search(r"^(?:void|uint16_t|int) " + name + r"\([^;]*?\)\s*\{", source, re.M)
    assert match, name
    # The selected rendering functions have no brace-containing string literals.
    end, depth = match.end(), 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[match.start():end]


harness = r'''
#include <cassert>
#include <cstdint>
#include <string>
#include <iostream>
#include <vector>
#include <limits>
#include <ctime>
#include <cstdio>
using String = std::string;
int clockReads=0;
unsigned int fakeMilliseconds=789;
bool fakeTimeAvailable=true;
bool readHalloweenClock(struct tm *now,unsigned int *milliseconds) {
    ++clockReads;if(!fakeTimeAvailable)return false;
    *now={};now->tm_hour=12;now->tm_min=34;now->tm_sec=56;*milliseconds=fakeMilliseconds;return true;
}
#define PANEL_WIDTH 64
#define PANEL_HEIGHT 32
unsigned long ticks = 0;
unsigned long millis() { return ticks; }
long random(long a, long b) {
    static uint32_t state = 1;
    state = state * 1664525U + 1013904223U;
    return a + state % (b - a);
}
String halloweenText = "TRICK OR TREAT!";
bool halloweenPointsRight = true, halloweenNeedsRedraw = true;
bool halloweenArrowScrolls = false;
int halloweenArrowOffset = 0;
int halloweenTextX = 64, halloweenScrollSpeed = 75;
unsigned long lastHalloweenStep = 0, lastHalloweenFrame = 0, halloweenAnimationStart = 0;
struct Panel {
    int frames = 0, prints = 0, heads = 0, pixels = 0, tip = 47, cursorX = 0, cursorY = 0;
    uint16_t ink = 0;
    uint32_t noiseRows = 0;
    int fullLines = 0, verticalLines = 0;
    String lastText,previousText;
    uint16_t canvas[32][64]={};
    bool cornersOnly=false;
    void point(int x, int y) { assert(x >= 0 && x < 64 && y >= 0 && y < 32); }
    uint16_t color565(int r, int g, int b) { return ((r & 248) << 8) | ((g & 252) << 3) | (b >> 3); }
    void clearScreen() { ++frames; for(auto &row:canvas)for(auto &pixel:row)pixel=0; }
    void drawPixel(int x, int y, uint16_t colour) { point(x, y); if(cornersOnly)assert((x<8 || x>=56) && (y<6 || y>=26)); ++pixels; canvas[y][x]=colour; noiseRows |= 1U << y; }
    void fillRect(int x, int y, int w, int h, uint16_t colour) { point(x, y); point(x+w-1, y+h-1); for(int py=y;py<y+h;++py)for(int px=x;px<x+w;++px)canvas[py][px]=colour; }
    void drawRect(int x,int y,int w,int h,uint16_t) { point(x,y); point(x+w-1,y+h-1); }
    void fillTriangle(int a,int b,int c,int d,int e,int f,uint16_t) { point(a,b); point(c,d); point(e,f); tip=e; }
    void fillRoundRect(int x,int y,int w,int h,int,uint16_t ink) { fillRect(x,y,w,h,ink); ++heads; }
    void drawLine(int a,int b,int c,int d,uint16_t) { point(a,b); point(c,d); }
    void drawFastHLine(int x,int y,int w,uint16_t) { point(x,y); point(x+w-1,y); if(w==64)++fullLines; }
    void drawFastVLine(int x,int y,int h,uint16_t) { point(x,y); point(x,y+h-1); if(h==32)++verticalLines; }
    void setTextWrap(bool wrap) { assert(!wrap); }
    void setTextSize(int size) { assert(size == 1 || size == 2); }
    void setTextColor(uint16_t colour) { ink=colour; }
    void setCursor(int x,int y) { cursorX=x; cursorY=y; }
    void print(const String &text) { ++prints; previousText=lastText; lastText=text; }
} panel;
Panel *display = &panel;
'''
effects = re.search(r"struct HalloweenEffects\s*\{.*?\};", source, re.S)
assert effects
harness += '#include "' + str(sketch.parent / "halloween_timing.h") + '"\n'
harness += "HalloweenBurst halloweenBursts[HALLOWEEN_BURST_COUNT];\n"
harness += effects.group(0) + "\nHalloweenEffects halloweenEffects;\n"
for name in [
    "resetHalloweenBursts", "updateHalloweenBursts", "resetHalloweenScroll",
    "drawHalloweenSymbol", "halloweenGlitchColour", "drawHalloweenArrow",
    "drawHalloweenSkeleton", "drawHalloweenGlitchScreen", "halloweenGlitchLevel",
    "drawHalloweenStaticBoxes", "drawHalloweenInterference", "drawHalloweenDanceInterference",
    "drawHalloweenTVStatic", "drawHalloweenTinyTime", "drawHalloweenClock", "drawHalloweenRestoring", "drawHalloween",
]:
    harness += "\n" + function(name) + "\n"

harness += r'''
int main() {
    halloweenEffects.mainClock=false;halloweenEffects.restoreClock=false;
    // The longer buildup has ten stages, with shorter stages towards the end.
    unsigned long start=0;
    for(int stage=0;stage<10;++stage) {
        assert(halloweenGlitchLevel(start)==stage);
        assert(halloweenGlitchLevel(HALLOWEEN_STAGE_ENDS[stage]-1)==stage);
        start=HALLOWEEN_STAGE_ENDS[stage];
    }
    assert(HALLOWEEN_CYCLE_MS==62000 && HALLOWEEN_BOO_START==44500);
    assert(halloweenGlitchLevel(HALLOWEEN_BOO_START)==0);
    // Independent random clocks: varying intervals, no common beat, higher late occupancy.
    int occupancy[2]={};
    for(int test=0;test<2;++test) {
        resetHalloweenBursts();
        std::vector<uint32_t> starts[6];
        bool previous[6]={};int independent=0;
        for(unsigned long t=0;t<30000;t+=20) {
            updateHalloweenBursts(t,test?9:1,false);
            int active=0;
            for(int channel=0;channel<6;++channel) {
                bool on=halloweenBursts[channel].active;
                if(on&&!previous[channel])starts[channel].push_back(t);
                previous[channel]=on;active+=on;
            }
            occupancy[test]+=active;
            if(active>0 && active<6)++independent;
        }
        assert(independent>100 && starts[0].size()>3 && starts[1].size()>3);
        assert(starts[0]!=starts[1]);
        bool varied=false;
        for(size_t i=2;i<starts[0].size();++i)
            varied |= starts[0][i]-starts[0][i-1] != starts[0][1]-starts[0][0];
        assert(varied);
    }
    assert(occupancy[1]>occupancy[0]*3);
    updateHalloweenBursts(30000,0,false);
    for(const auto &burst:halloweenBursts)assert(!burst.active && !burst.initialized);
    // Timer subtraction also works through a 32-bit clock wrap.
    auto &wrapped=halloweenBursts[BURST_STATIC];wrapped.initialized=true;
    wrapped.waitStarted=std::numeric_limits<uint32_t>::max()-50;wrapped.wait=60;
    updateHalloweenBursts(20,1,false);assert(wrapped.active);
    // Rendering intensity, whole-panel noise and small monochrome patches.
    for(auto &burst:halloweenBursts)burst.active=true;
    int pixels=panel.pixels,lines=panel.fullLines;
    drawHalloweenInterference(1000);assert(panel.pixels==pixels);
    drawHalloweenInterference(43500);assert(panel.pixels-pixels>=1000 && panel.fullLines-lines>=9);
    pixels=panel.pixels;drawHalloweenStaticBoxes(43500,9);assert(panel.pixels-pixels==504);
    halloweenEffects.staticBoxes=false;pixels=panel.pixels;
    drawHalloweenStaticBoxes(43500,9);assert(panel.pixels==pixels);halloweenEffects.staticBoxes=true;
    // Early scrolling remains clear and moves left in either arrow direction.
    for(bool right:{false,true}) {
        ticks=0;halloweenPointsRight=right;resetHalloweenScroll();drawHalloween();
        assert(halloweenTextX==64 && panel.tip==(right?47:16));
        ticks=75;drawHalloween();assert(halloweenTextX==63 && panel.cursorY==17);
        int frames=panel.frames;drawHalloween();assert(panel.frames==frames);
    }
    // A random arrow/text burst changes only the rendered signal, not the saved data.
    ticks=14000;
    for(int channel:{BURST_ARROW,BURST_TEXT}) {
        auto &burst=halloweenBursts[channel];burst.initialized=true;burst.active=true;
        burst.started=ticks;burst.duration=500;
    }
    int prints=panel.prints;drawHalloween();assert(panel.prints==prints+2);
    // BOO stays readable; skeletons pause the message and remain visible.
    int saved=halloweenTextX;
    ticks=HALLOWEEN_BOO_START;drawHalloween();assert(panel.lastText=="BOO!" && panel.cursorX==8);
    ticks=HALLOWEEN_DANCE_START;int heads=panel.heads;drawHalloween();assert(panel.heads==heads+2);
    // Corner bursts stay in corners; sparse full-screen noise is separate.
    halloweenBursts[BURST_DANCE_CORNERS].active=true;
    halloweenBursts[BURST_DANCE_SCREEN].active=false;
    panel.cornersOnly=true;pixels=panel.pixels;drawHalloweenDanceInterference();
    assert(panel.pixels==pixels+56);panel.cornersOnly=false;
    halloweenBursts[BURST_DANCE_CORNERS].active=false;
    halloweenBursts[BURST_DANCE_SCREEN].active=true;
    pixels=panel.pixels;drawHalloweenDanceInterference();assert(panel.pixels==pixels+16);
    // TV static lasts exactly two seconds, followed by the calm restoring screen.
    ticks=HALLOWEEN_TV_START;pixels=panel.pixels;drawHalloween();assert(panel.pixels==pixels+2048 && halloweenTextX==saved);
    ticks=HALLOWEEN_RESTORE_START-40;pixels=panel.pixels;drawHalloween();assert(panel.pixels==pixels+2048);
    pixels=panel.pixels;lines=panel.fullLines;
    ticks=HALLOWEEN_RESTORE_START;drawHalloween();assert(panel.lastText=="Signal...");
    ticks=HALLOWEEN_RESTORE_START+4740;drawHalloween();assert(panel.lastText=="Ready");
    ticks=HALLOWEEN_RESUME_START-40;drawHalloween();assert(panel.pixels==pixels && panel.fullLines==lines);
    ticks=HALLOWEEN_RESUME_START;drawHalloween();assert(panel.lastText==halloweenText && halloweenTextX==saved);
    // All checkboxes still disable their effects, including dance interference.
    halloweenEffects.staticNoise=halloweenEffects.staticBoxes=halloweenEffects.scanlines=halloweenEffects.tears=false;
    halloweenEffects.arrowJumps=halloweenEffects.textGlitches=halloweenEffects.screenGlitch=false;
    halloweenEffects.skeletons=halloweenEffects.tvStatic=halloweenEffects.restoring=halloweenEffects.decorations=halloweenEffects.colours=false;
    pixels=panel.pixels;for(auto &burst:halloweenBursts)burst.active=true;
    drawHalloweenInterference(43500);drawHalloweenDanceInterference();assert(panel.pixels==pixels);
    ticks=0;resetHalloweenScroll();
    for(unsigned long t:{HALLOWEEN_BOO_START,HALLOWEEN_DANCE_START,HALLOWEEN_TV_START,HALLOWEEN_RESTORE_START}) {
        ticks=t;prints=panel.prints;heads=panel.heads;drawHalloween();
        assert(panel.prints==prints+1 && panel.heads==heads && panel.lastText==halloweenText);
    }
    // Optional moving arrow and every effect over multiple complete minute cycles.
    halloweenArrowScrolls=true;
    for(bool right:{false,true}) {
        halloweenPointsRight=right;ticks=0;resetHalloweenScroll();drawHalloween();
        ticks=75;drawHalloween();assert(halloweenArrowOffset==(right?1:-1));
    }
    halloweenEffects=HalloweenEffects();
    for(bool right:{false,true}) for(int length:{0,1,120}) {
        halloweenText=String(length,'A');halloweenPointsRight=right;ticks=0;resetHalloweenScroll();
        for(ticks=0;ticks<180000;ticks+=20)drawHalloween();
    }
    // Random final-stage text corruption is frequent, and the original returns.
    halloweenArrowScrolls=false;halloweenText="HELLO";ticks=0;resetHalloweenScroll();drawHalloween();
    int scrambled=0;
    for(ticks=43000;ticks<44500;ticks+=40){drawHalloween();scrambled+=panel.lastText!="HELLO";}
    assert(scrambled>5 && halloweenText=="HELLO");
    ticks=HALLOWEEN_RESUME_START;drawHalloween();assert(panel.lastText=="HELLO");
    // Clock overlays are optional, protected early, corruptible late, and absent in cutaways.
    halloweenEffects=HalloweenEffects();halloweenEffects.mainClock=true;halloweenEffects.restoreClock=true;
    auto clockRegion=[](){std::vector<uint16_t> image;for(int y=0;y<6;++y)for(int x=35;x<64;++x)image.push_back(panel.canvas[y][x]);return image;};
    panel.clearScreen();drawHalloweenClock(false,false);auto cleanClock=clockRegion();
    ticks=0;resetHalloweenScroll();drawHalloween();assert(clockRegion()==cleanClock);
    ticks=14000;
    auto &early=halloweenBursts[BURST_STATIC];early.initialized=true;early.active=true;early.started=ticks;early.duration=1000;
    drawHalloween();assert(clockRegion()==cleanClock);
    ticks=43500;
    for(int channel:{BURST_TEXT,BURST_STATIC}) {auto &burst=halloweenBursts[channel];burst.initialized=true;burst.active=true;burst.started=ticks;burst.duration=1000;}
    drawHalloween();assert(clockRegion()!=cleanClock);
    for(unsigned long t:{HALLOWEEN_BOO_START,HALLOWEEN_DANCE_START,HALLOWEEN_TV_START}) {
        ticks=t;int reads=clockReads;drawHalloween();assert(clockReads==reads);
    }
    // Five seconds of restoration contain six distinct, stable status messages.
    const char *headings[]={"Restoring","Loading","Checking","Syncing","Starting","Connected"};
    const unsigned long stages[]={0,1000,2000,3000,4000,4700};
    for(int i=0;i<6;++i){panel.clearScreen();drawHalloweenRestoring(stages[i]);assert(panel.previousText==headings[i]);}
    auto preciseRegion=[](){std::vector<uint16_t> image;for(int y=23;y<28;++y)for(int x=0;x<64;++x)image.push_back(panel.canvas[y][x]);return image;};
    panel.clearScreen();drawHalloweenClock(true,false);auto first=preciseRegion();
    fakeMilliseconds=790;panel.clearScreen();drawHalloweenClock(true,false);
    auto second=preciseRegion();
    assert(first!=second);
    fakeTimeAvailable=false;drawHalloweenClock(true,false);fakeTimeAvailable=true;
    halloweenEffects.restoreClock=false;int reads=clockReads;drawHalloweenRestoring(2000);assert(clockReads==reads);
    halloweenEffects.mainClock=false;ticks=0;resetHalloweenScroll();reads=clockReads;drawHalloween();assert(clockReads==reads);
    assert(HALLOWEEN_RESTORE_START-HALLOWEEN_TV_START==2000);
    assert(HALLOWEEN_RESUME_START-HALLOWEEN_RESTORE_START==5000);
    // Scroll speed is independent of random animation timing.
    ticks=0;halloweenScrollSpeed=250;resetHalloweenScroll();drawHalloween();
    ticks=40;drawHalloween();assert(halloweenTextX==64);
    ticks=250;drawHalloween();assert(halloweenTextX==63);
    halloweenScrollSpeed=20;resetHalloweenScroll();drawHalloween();ticks+=20;drawHalloween();assert(halloweenTextX==63);
    std::cout<<"Random effects, 62-second cycle, five-second restoration, optional clocks and drawing bounds passed.\n";
}
'''

with tempfile.TemporaryDirectory(prefix="matrix-halloween-check-") as directory:
    path = Path(directory)
    (path / "check.cpp").write_text(harness)
    subprocess.run(["c++", "-std=c++11", "-Wall", "-Wextra", "-Werror",
                    str(path / "check.cpp"), "-o", str(path / "check")], check=True)
    subprocess.run([str(path / "check")], check=True)
