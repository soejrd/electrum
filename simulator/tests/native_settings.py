#!/usr/bin/env python3
"""Terminal-only SETTINGS regression: menu navigation, SYSTEM options, BURST boot (power-on and preview) and RENAME with random names."""
import ctypes as C
import pathlib
import sys
import time
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]))
from native import Application
app=Application(audio=False)
seq=0
def event(ident,down):
    global seq
    seq+=1
    app.call('settings','input',dict(type='button',id=ident,down=down,seq=seq))
    app.lib.md_live_render_test(app.handle,(C.c_float*2)(),0)
def tap(ident):event(ident,True);event(ident,False)
def chord(*ids):
    for ident in ids:event(ident,True)
    for ident in reversed(ids):event(ident,False)
def snap():return app.call('settings')['snapshot']
def display():return snap()['display']
try:
    # Power-on: BURST runs, any key skips it without acting; it also ends by itself.
    app.lib.md_live_boot(app.handle,time.monotonic());assert snap()['page']=='boot' and display()['viewId']==16
    tap('setting');assert snap()['page']=='source' # skipped, SETTINGS not opened
    app.lib.md_live_boot(app.handle,time.monotonic()-2.0);assert snap()['page']=='source' # finished on its own
    # SETTINGS root: PATTERN / RENAME / SYSTEM. NO leaves to the page it came from.
    tap('filter');tap('setting');d=display();assert d['viewId']==17 and d['setScreen']==0 and d['setCursor']==0
    tap('up');assert display()['setCursor']==0;tap('down');tap('down');tap('down');assert display()['setCursor']==2
    tap('no');assert snap()['page']=='filter'
    # SYSTEM: DISPLAY / SCREEN SAVER / LEDS / COLOURS (the panel's look), PICKER and BOOT ANIM change with left/right;
    # entering slides in from the right, going back from the left; seven rows scroll five at a time.
    tap('setting');tap('down');tap('down');tap('yes');d=display()
    assert d['setScreen']==2 and d['setCursor']==0 and d['setDisplay']==4 and d['setPicker']==0 and d['setBoot']==1
    assert d['slideDir']==1 and d['slideScreen']==0 and d['slideCursor']==2 and d['slideAge']<14
    tap('right');assert display()['setDisplay']==5;tap('left');tap('left');assert display()['setDisplay']==3
    tap('down');tap('right');assert display()['setSaver']==1
    tap('down');tap('left');assert display()['setLeds']==3
    tap('down')
    for _ in range(9):tap('right')
    assert display()['setColours']==7
    tap('down');tap('right');d=display();assert d['setPicker']==1 and d['setFirst']==0;tap('left');assert display()['setPicker']==0
    tap('down');d=display();assert d['setCursor']==5 and d['setFirst']==1;tap('left');assert display()['setBoot']==0
    tap('yes');assert display()['setBoot']==1 and snap()['page']=='settings' # YES while OFF switches it on
    tap('yes');assert snap()['page']=='boot' # YES while on previews the animation
    tap('up');d=display();assert snap()['page']=='settings' and d['setScreen']==2 and d['setCursor']==5 # any key returns to SYSTEM
    tap('down');d=display();assert d['setCursor']==6 and d['setFirst']==2;tap('right');assert display()['setScreen']==2
    tap('no');d=display();assert d['setScreen']==0 and d['setCursor']==2 and d['slideDir']==2 and d['slideScreen']==2
    # RENAME: 12 characters, wheel, SHIFT+YES random name, YES writes the pattern name.
    tap('up');assert display()['setCursor']==1;tap('yes');d=display()
    assert d['setScreen']==3 and d['name']=='UNTITLED    ' and d['setCursor']==0
    tap('up');assert display()['name'][0]=='V' and display()['nameSpin']==1 and display()['nameSpinAge']<255
    tap('down');tap('down');assert display()['name'][0]=='T'
    for _ in range(11):tap('right')
    assert display()['setCursor']==11;tap('right');assert display()['setCursor']==11
    tap('no');assert display()['setScreen']==0 and snap()['patternName']=='UNTITLED' # NO discards
    tap('yes');chord('shift','yes');d=display();name=d['name'].rstrip()
    assert d['nameScrambleAge']<255 and name and name!='UNTITLED' and len(d['name'])==12
    tap('yes');assert snap()['patternName']==name and display()['toast']==13 and display()['setScreen']==0
    names={name}
    for _ in range(12):tap('yes');chord('shift','yes');names.add(display()['name'].rstrip());tap('no')
    assert len(names)>5 # random names vary
    # An empty name is refused with a toast.
    tap('yes')
    for i in range(12):
        while display()['name'][i]!=' ':tap('up')
        tap('right')
    tap('yes');assert display()['toast']==14 and display()['setScreen']==3 and snap()['patternName']==name
    tap('setting');assert snap()['page']!='settings'
    # Page keys leave the menu and act.
    tap('setting');tap('amp');assert snap()['page']=='amp'
    print('PASS settings menu, system options, boot skip/preview, rename and random names')
finally:app.close()
