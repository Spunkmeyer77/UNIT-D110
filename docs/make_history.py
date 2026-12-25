from reportlab.pdfgen import canvas
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.lib.pagesizes import A4
from reportlab.lib.utils import simpleSplit
import os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
for n,f in (('W','Michroma-Regular'),('S','LiberationSans-Regular'),('B','LiberationSans-Bold')): pdfmetrics.registerFont(TTFont(n,f'../Assets/{f}.ttf'))
H=[('0.4.1',['The logo is no longer a link. The store link is in the About window.']),('0.4.0',['ON/OFF button for the reverb. It can be automated, and it stays as you set it when you change sounds.','The Transistor Labs logo opens the Gumroad store.']),('0.3.0',['Drop-down list of all 258 waves, with number and name, for each of the four partials. On the EDIT page click a partial\'s name or the wave display. On the main page press WAVE LIST.','Drop-down list of all 128 sounds, 64 patches and your presets: click the display at the top, on either page.','Opens .syx files: tones, patches and whole banks, from the FILE button or by dropping them on the window. The tones appear in the sound list.','Saves the current sound as .syx, for a real D-110 or the D110 Editor.']),('0.2.0',['New EDIT page with all 58 settings of each partial, as on the original.','Tone structures 1 to 13 for A+B and C+D: mix, ring modulation or stereo, with a diagram.','Pitch, filter and volume envelopes you can draw with the mouse or type as numbers.','RANDOM button: new sound, waves only, envelopes only, small changes, or a single partial.','UNDO for random, paste, wave and structure changes.','Copy and paste between partials, sustain on/off, and tone renaming (click the display on the EDIT page).','In patches, each of the 8 parts can be edited.']),('0.1.0',['First version.','128 preset sounds, 64 factory patches, 256 waves and the rhythm sounds, played from your own D-110 ROM files.','LOW control: plays any sound up to 5 octaves lower.','Four layers, each with its own wave, on/off switch, filter and envelope. As on the original, the filter works on the synth waves only.','Output board modelled from the service notes with SPICE.','Reverb with 4 types (Room, Hall, Plate, Delay).','Save your own presets.','AU, VST3 and standalone app for Mac.'])]
w,h=A4; c=canvas.Canvas('UNIT-D110-Update-History.pdf',pagesize=A4); c.setTitle('UNIT D110 Update History')
def head():
    c.setFillColorRGB(.09,.1,.1); c.rect(0,h-110,w,110,0,1); c.setFillColorRGB(.3,.71,.94); c.setFont('W',26); c.drawString(50,h-62,'UNIT D110'); c.setFillColorRGB(1,1,1); c.setFont('S',13); c.drawString(50,h-86,'Update history   |   Transistor Labs'); return h-150
y=head()
for v,items in H:
    L=[simpleSplit(f'{i}. {t}','S',11.5,w-120) for i,t in enumerate(items,1)]; need=34+sum(16*len(x)+5 for x in L)
    if y-need<50: c.showPage(); y=head()
    c.setFillColorRGB(.05,.4,.65); c.setFont('B',16); c.drawString(50,y,f'Version {v}'); y-=26; c.setFillColorRGB(.1,.1,.1); c.setFont('S',11.5)
    for x in L:
        for q in x: c.drawString(60,y,q); y-=16
        y-=5
    y-=14
c.save()
