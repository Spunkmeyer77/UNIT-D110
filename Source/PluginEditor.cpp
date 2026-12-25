#include "PluginEditor.h"
#include "BinaryData.h"
#include "DotFont.h"
using namespace juce;
static constexpr int W = 1280, H = 800;
static const char* kNote[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static String noteName(int n) { return String(kNote[((n%12)+12)%12]) + String(int(std::floor(n/12.0)) - 1); }

// ------------------------------------------------------------------ look
Look::Look()
{
    wide = Typeface::createSystemTypefaceFor(BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize); sans = Typeface::createSystemTypefaceFor(BinaryData::LiberationSansRegular_ttf, BinaryData::LiberationSansRegular_ttfSize); bold = Typeface::createSystemTypefaceFor(BinaryData::LiberationSansBold_ttf, BinaryData::LiberationSansBold_ttfSize);
    setDefaultSansSerifTypeface(sans);
    setColour(PopupMenu::backgroundColourId, Colour(0xff141516)); setColour(PopupMenu::textColourId, Colour(0xfff2f4f5)); setColour(PopupMenu::highlightedBackgroundColourId, Colour(0xff4db4f0)); setColour(PopupMenu::highlightedTextColourId, Colour(0xff06121a)); setColour(ComboBox::textColourId, Colour(0xfff2f4f5));
}
void Look::drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    if (b.getProperties()["clear"]) return;
    auto r = b.getLocalBounds().toFloat().reduced(1.f); ColourGradient c(Colour(down ? 0xff202224 : over ? 0xff484b4e : 0xff3a3c3f), 0, r.getY(), Colour(0xff0c0d0e), 0, r.getBottom(), false); c.addColour(0.45, Colour(0xff17181a));
    g.setColour(Colours::black); g.fillRoundedRectangle(b.getLocalBounds().toFloat(), 3.5f); g.setGradientFill(c); g.fillRoundedRectangle(r, 3.f); g.setColour(Colours::white.withAlpha(.22f)); g.fillRect(r.getX()+2, r.getY(), r.getWidth()-4, 1.f);
}
void Look::drawButtonText(Graphics& g, TextButton& b, bool, bool)
{
    if (b.getProperties()["clear"] || b.getProperties()["blank"]) return;
    if (b.getProperties()["down"]) { const auto c = b.getLocalBounds().toFloat().getCentre(); Path q; q.startNewSubPath(c.x-4,c.y-2.5f); q.lineTo(c.x,c.y+2.5f); q.lineTo(c.x+4,c.y-2.5f); g.setColour(Colour(0xfff2f4f5)); g.strokePath(q,PathStrokeType(2.f)); return; }
    if (b.getProperties()["two"]) { auto r2 = b.getLocalBounds().toFloat(); g.setFont(text(13.f)); g.setColour(Colour(0xfff2f4f5)); g.drawText(b.getButtonText().upToFirstOccurrenceOf("|",false,false),r2.withTrimmedBottom(r2.getHeight()/2).translated(0,2),Justification::centredBottom); g.setColour(Colour(0xff6cc2f5)); g.setFont(text(15.f)); g.drawText(b.getButtonText().fromFirstOccurrenceOf("|",false,false),r2.withTrimmedTop(r2.getHeight()/2).translated(0,2),Justification::centredTop); return; }
    if (b.getProperties()["led"]) { const bool lit = b.getToggleState(); const auto r4 = b.getLocalBounds().toFloat(); const auto led = Rectangle<float>(10,10).withCentre({r4.getX()+15,r4.getCentreY()}); g.setColour(lit ? Colour(0xff4db4f0) : Colour(0xff2a2d2f)); g.fillEllipse(led); g.setColour(Colours::black); g.drawEllipse(led,1); g.setColour(Colour(0xfff2f4f5)); g.setFont(text(14.f)); g.drawText(b.getButtonText(),r4.withTrimmedLeft(24).withTrimmedRight(6),Justification::centred); return; }
    const int kind = b.getProperties()["arrow"]; auto r = b.getLocalBounds().toFloat(); const bool on = b.getToggleState(), tabby = b.getProperties()["tab"]; const Colour fg = on ? Colour(0xff8fd2fa) : Colour(0xfff2f4f5).withAlpha(b.isEnabled() ? 1.f : .4f);
    auto f = text(b.getWidth() < 64 ? 13.f : b.getWidth() < 78 ? 14.f : 15.f); g.setFont(f); const float tw = b.getButtonText().isEmpty() ? 0.f : GlyphArrangement::getStringWidth(f, b.getButtonText()); g.setColour(fg);
    if (tabby) { g.drawText(b.getButtonText(), r.withTrimmedBottom(8), Justification::centred); g.setColour(on ? Colour(0xff4db4f0) : Colour(0xff3a3d40)); g.fillRect(Rectangle<float>(34,3).withCentre({r.getCentreX(), r.getBottom()-9})); return; }
    const float aw = kind ? 8.f : 0.f, gap = kind && tw > 0 ? 12.f : 0.f; float x = r.getCentreX() - (tw+aw+gap)/2 - (b.getProperties()["menu"] ? 10.f : 0.f);
    auto arrow = [&](float ax, bool left) { Path q; const float cy = r.getCentreY(); q.startNewSubPath(ax + (left ? aw : 0), cy-6); q.lineTo(ax + (left ? 0 : aw), cy); q.lineTo(ax + (left ? aw : 0), cy+6); g.strokePath(q, PathStrokeType(2.2f)); };
    if (kind < 0) { arrow(x, true); x += aw+gap; } if (tw > 0) g.drawText(b.getButtonText(), Rectangle<float>(x, r.getY(), tw+2, r.getHeight()), Justification::centredLeft); if (kind > 0) arrow(x+tw+gap, false); if (b.getProperties()["menu"]) { Path q; const float ax = x+tw+16, cy = r.getCentreY(); q.startNewSubPath(ax-4.5f,cy-2.5f); q.lineTo(ax,cy+2.5f); q.lineTo(ax+4.5f,cy-2.5f); g.strokePath(q,PathStrokeType(2.f)); }
}
void Look::drawRotarySlider(Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider& s)
{
    const auto c = Rectangle<int>(x,y,w,h).toFloat().getCentre(); const bool big = s.getProperties()["big"]; const float k = jmin(w,h)/ (big ? 170.f : 60.f); const float alpha = s.isEnabled() ? 1.f : .35f; g.setOpacity(1.f);
    auto disc = [&](float r) { return Rectangle<float>(2*r*k,2*r*k).withCentre(c); }; auto at = [&](float a, float r) { return c + Point<float>(std::sin(a)*r*k, -std::cos(a)*r*k); };
    const float a0 = -2.3562f, a = a0 + pos*4.7124f; const int nt = big ? 6 : 11;
    for (int i=0;i<nt;i++) { const float t = a0 + 4.7124f*float(i)/float(nt-1); const bool lit = big && i <= roundToInt(s.getValue()); g.setColour((big ? (lit ? Colour(0xff4db4f0) : Colour(0xff8a8f92)) : Colour(0xffe6e9ea)).withAlpha(alpha)); g.drawLine({at(t, big?64.f:23.f), at(t, big?79.f:27.5f)}, (big?4.f:1.5f)*k); }
    const float R = big ? 58.f : 20.f; g.setColour(Colour(0xff050505)); g.fillEllipse(disc(R)); g.setColour(Colour(0xff1b1c1e)); g.fillEllipse(disc(R*.95f)); g.setColour(Colour(0xff45494c).withAlpha(alpha));
    const int ribs = big ? 52 : 28; for (int i=0;i<ribs;i++) { const float t = a + MathConstants<float>::twoPi*float(i)/float(ribs); g.drawLine({at(t,R*.86f), at(t,R*.97f)}, (big?2.8f:1.6f)*k); }
    auto top = disc(R*.8f); ColourGradient m(Colour(0xff4a4d50), top.getX()+top.getWidth()*.4f, top.getY()+top.getHeight()*.3f, Colour(0xff0b0c0c), top.getX()+top.getWidth()*.4f, top.getY()+top.getHeight()*1.12f, true); m.addColour(.55, Colour(0xff1f2022)); g.setGradientFill(m); g.fillEllipse(top);
    g.setColour(Colours::white.withAlpha(alpha)); Path q; q.startNewSubPath(at(a,R*.4f)); q.lineTo(at(a,R*.74f)); g.strokePath(q, PathStrokeType((big?6.f:3.f)*k, PathStrokeType::curved, PathStrokeType::rounded));
}
void Look::drawComboBox(Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    Rectangle<float> r(.5f,.5f,float(w)-1,float(h)-1); g.setColour(Colour(0xff0a0b0b)); g.fillRoundedRectangle(r,3); g.setColour(Colour(0xff6b7073)); g.drawRoundedRectangle(r,3,1);
    Path q; const float x = float(w)-16, y = float(h)/2; q.startNewSubPath(x-4,y-2); q.lineTo(x,y+2.5f); q.lineTo(x+4,y-2); g.setColour(Colour(0xfff2f4f5)); g.strokePath(q, PathStrokeType(1.8f));
}
void Look::drawScrollbar(Graphics& g, ScrollBar&, int x, int y, int w, int, bool, int start, int size, bool, bool) { g.setColour(Colour(0xff54585b)); g.fillRoundedRectangle(float(x)+1, float(y+start), float(w)-2, float(size), 4.f); }
void Look::well(Graphics& g, Rectangle<float> r)
{
    g.setColour(Colours::white.withAlpha(.10f)); g.drawRoundedRectangle(r.translated(0,1), 5, 1); g.setColour(Colours::black.withAlpha(.34f)); g.fillRoundedRectangle(r,5);
    g.setGradientFill(ColourGradient(Colours::black.withAlpha(.65f),0,r.getY(),Colours::transparentBlack,0,r.getY()+4,false)); g.fillRoundedRectangle(r,5);
}
void Look::lcd(Graphics& g, Rectangle<float> r, float px, float py)
{
    g.setColour(Colours::black.withAlpha(.6f)); g.fillRoundedRectangle(r.translated(0,2).expanded(1),5); g.setColour(Colour(0xff060707)); g.fillRoundedRectangle(r,4); g.setColour(Colour(0xff5c6063)); g.drawRoundedRectangle(r.reduced(.5f),4,1);
    auto s = r.reduced(px,py); g.setColour(Colour(0xff93b356)); g.fillRect(s); const Colour e = Colour(0xff28400a).withAlpha(.42f), z = e.withAlpha(0.f); const float d = 12;
    g.setGradientFill(ColourGradient(e,0,s.getY(),z,0,s.getY()+d,false)); g.fillRect(s); g.setGradientFill(ColourGradient(e,0,s.getBottom(),z,0,s.getBottom()-d,false)); g.fillRect(s); g.setGradientFill(ColourGradient(e,s.getX(),0,z,s.getX()+d,0,false)); g.fillRect(s); g.setGradientFill(ColourGradient(e,s.getRight(),0,z,s.getRight()-d,0,false)); g.fillRect(s);
}
void Look::dots(RectangleList<float>& l, const String& t, int col, int row, Point<float> o, float k)
{
    for (int i=0;i<t.length();i++) { int c = int(t[i]) - 32; if (c<0 || c>95) c = 0; for (int r=0;r<7;r++) for (int b=0;b<5;b++) if ((kDotFont[c][r]>>(4-b))&1) l.addWithoutMerging({o.x+float(col+i*6+b)*k, o.y+float(row+r)*k, k*.88f, k*.88f}); }
}

// ------------------------------------------------------------------ panel
Panel::Panel(UnitProcessor& proc) : p(proc), e(proc.engine)
{
    metal = ImageCache::getFromMemory(BinaryData::metal_jpg, BinaryData::metal_jpgSize); setLookAndFeel(&look); setSize(W,H);
    auto add = [&](TextButton& b, int arrow, std::function<void()> f) { b.getProperties().set("arrow",arrow); b.onClick = std::move(f); b.setWantsKeyboardFocus(false); addAndMakeVisible(b); };
    add(prev,-1,[this]{ p.step(-1); refresh(); }); add(next,1,[this]{ p.step(1); refresh(); }); prev.setTitle("Previous sound"); next.setTitle("Next sound");
    logo.getProperties().set("clear",true); logo.setTitle("Open the Transistor Labs store"); logo.setMouseCursor(MouseCursor::PointingHandCursor); add(logo,0,[]{ URL("https://ticcoross.gumroad.com/").launchInDefaultBrowser(); }); logo.onStateChange = [this]{ repaint(0,0,270,110); };
    lcdB.getProperties().set("clear",true); lcdB.setTitle("Choose a sound from a list"); add(lcdB,0,[this]{ soundMenu(); });
    add(save,0,[this]{ if (naming) finishNaming(true); else fileMenu(); });
    add(aboutB,0,[this]{ showAbout(!about); }); add(wPrev,-1,[this]{ stepWave(-1); }); add(wNext,1,[this]{ stepWave(1); }); wList.getProperties().set("menu",true); add(wList,0,[this]{ edit.waveMenu(layer,&wList); });
    add(editB,0,[this]{ if (e.isOpen()) setEditing(!editing); }); for (int i=0;i<8;i++) { partB[i].setButtonText(String(i+1)); partB[i].setTitle("Part " + String(i+1)); add(partB[i],0,[this,i]{ e.setPart(i); refresh(); }); }
    addChildComponent(edit); edit.onPartial = [this](int l){ setLayer(l); }; edit.say = [this](const String& t){ say(t); }; edit.changed = [this]{ repaint(); };
    const char* tn[3] = {"Sounds","Patches","Waves"}; for (int i=0;i<3;i++) { tabs[i].setButtonText(tn[i]); tabs[i].getProperties().set("tab",true); add(tabs[i],0,[this,i]{ setTab(i); }); }
    for (auto* t : {&search,&nameBox}) { t->setFont(look.text(17.f)); t->setColour(TextEditor::backgroundColourId, Colour(0xff0a0b0b)); t->setColour(TextEditor::textColourId, white); t->setColour(TextEditor::outlineColourId, Colour(0xff6b7073)); t->setColour(TextEditor::focusedOutlineColourId, blue); t->setIndents(12,8); addAndMakeVisible(t); }
    search.setTextToShowWhenEmpty("Search", Colour(0xffa9aeb1)); search.onTextChange = [this]{ rebuildRows(); }; search.onEscapeKey = [this]{ search.clear(); unfocusAllComponents(); }; search.onReturnKey = [this]{ if (rows.size()) pick(0); unfocusAllComponents(); };
    nameBox.setInputRestrictions(20); nameBox.onReturnKey = [this]{ finishNaming(true); }; nameBox.onEscapeKey = [this]{ finishNaming(false); };
    list.setModel(this); list.setRowHeight(36); list.setColour(ListBox::backgroundColourId, Colours::transparentBlack); list.getViewport()->setScrollBarThickness(10); addAndMakeVisible(list);
    auto knob = [&](Slider& s, const String& nm, int hi) { s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag); s.setTextBoxStyle(Slider::NoTextBox,true,0,0); s.setRange(0,hi,1); s.setTitle(nm); s.setWantsKeyboardFocus(false); addAndMakeVisible(s); };
    knob(low,"Low",5); low.getProperties().set("big",true); low.setMouseDragSensitivity(160); const char* kn[7] = {"Cutoff","Reso","Env","Attack","Decay","Sustain","Release"};
    for (int i=0;i<7;i++) { knob(knobs[i],kn[i],100); knobs[i].onValueChange = [this,i]{ e.set(layer, Engine::Field(i), int(knobs[i].getValue())); repaint(); }; }
    knob(revTime,"Reverb time",7); knob(revLevel,"Reverb level",7); revType.addItemList({"Room","Hall","Plate","Delay"},1); addAndMakeVisible(revType);
    revOn.getProperties().set("led",true); revOn.setClickingTogglesState(true); revOn.setTitle("Reverb on or off"); add(revOn,0,nullptr); aOn = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.params,"revon",revOn); revOn.onStateChange = [this]{ refresh(); };
    using SA = AudioProcessorValueTreeState::SliderAttachment; aLow = std::make_unique<SA>(p.params,"low",low); aTime = std::make_unique<SA>(p.params,"revtime",revTime); aLevel = std::make_unique<SA>(p.params,"revlevel",revLevel); aType = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.params,"revtype",revType);
    for (auto* s : {&low,&revTime,&revLevel}) { auto old = s->onValueChange; s->onValueChange = [this,old]{ if (old) old(); repaint(); }; }
    mainOnly = {&revOn,&wList,&wPrev,&wNext,&search,&list,&low,&revTime,&revLevel,&revType,&tabs[0],&tabs[1],&tabs[2]}; for (auto& k : knobs) mainOnly.push_back(&k); if (e.patchMode()) tab = 1; setTab(tab); startTimerHz(30);
}
void Panel::openName(bool tone)
{
    if (!e.isOpen()) return; naming = true; renaming = tone; nameBox.setInputRestrictions(tone ? 10 : 20); nameBox.setText(tone ? String(e.toneName(e.part())) : p.userIx >= 0 ? p.userNames[p.userIx] : String(e.patchMode() ? e.patchName(e.patch()) : e.toneName(0))); refresh(); nameBox.grabKeyboardFocus(); nameBox.selectAll();
}
Panel::~Panel() { setLookAndFeel(nullptr); }
Rectangle<float> Panel::layerBox(int l) const { return {306.f + 242.f*float(l), 414.f, 228.f, 84.f}; }
void Panel::resized()
{
    prev.setBounds(306,20,52,76); next.setBounds(964,20,52,76); editB.setBounds(1030,20,71,40); save.setBounds(1109,20,72,40); aboutB.setBounds(1189,20,71,40); edit.setBounds(0,110,W,690); for (int i=0;i<8;i++) partB[i].setBounds(700+(i%4)*64,20+(i/4)*39,60,37);
    for (int i=0;i<3;i++) tabs[i].setBounds(32+i*84,122,80,40); search.setBounds(32,172,248,38); list.setBounds(32,220,248,438); nameBox.setBounds(390,38,290,40);
    wPrev.setBounds(306,360,227,40); wList.setBounds(547,360,228,40); wNext.setBounds(789,360,227,40); low.setBounds(1060,160,170,170);
    const float gw = 926.f/3; auto place = [&](Slider& s, int group, int i, int n) { const float x = 306 + float(group)*(gw+14) + 14, w = (gw-28)/float(n); s.setBounds(Rectangle<float>(60,60).withCentre({x + w*(float(i)+.5f), 584.f}).toNearestInt()); };
    for (int i=0;i<3;i++) place(knobs[i],0,i,3); for (int i=0;i<4;i++) place(knobs[3+i],1,i,4); place(revTime,2,0,2); place(revLevel,2,1,2); revType.setBounds(1136,522,110,30); revOn.setBounds(1066,522,62,30); logo.setBounds(14,22,262,70);
}
void Panel::setTab(int t) { tab = t; for (int i=0;i<3;i++) tabs[i].setToggleState(i==t, dontSendNotification); search.clear(); rebuildRows(); const int r = rows.indexOf(selectedId()); if (r >= 0) list.scrollToEnsureRowIsOnscreen(jmin(rows.size()-1, r+4)); refresh(); }
String Panel::rowName(int id) const { if (tab==0) return id < Engine::kAllSounds ? String(e.soundName(id)) : p.userNames[id-Engine::kAllSounds]; if (tab==1) return e.patchName(id); return e.waveName(id-2); }
String Panel::rowNo(int id) const { if (tab==0) return id < Engine::kSounds ? String(id+1) : id < Engine::kAllSounds ? "i" + String(id-Engine::kSounds+1).paddedLeft('0',2) : "U" + String(id-Engine::kAllSounds+1); if (tab==1) return String(id/8+1)+String(id%8+1); return id < 2 ? String() : String(id-1); }
int Panel::selectedId() const { if (!e.isOpen()) return -1; if (tab==0) return e.patchMode() ? -1 : p.userIx >= 0 ? Engine::kAllSounds+p.userIx : e.sound(); if (tab==1) return e.patchMode() ? e.patch() : -1; return e.layerWave(layer)+2; }
void Panel::rebuildRows()
{
    rows.clear(); if (e.isOpen()) { const int n = tab==0 ? Engine::kAllSounds+p.userNames.size() : tab==1 ? (e.patchesReady() ? Engine::kPatches : 0) : Engine::kWaves+2; for (int i=0;i<n;i++) if ((tab==0 && i<Engine::kAllSounds ? e.hasSound(i) : tab==1 ? e.hasPatch(i) : true) && (search.isEmpty() || rowName(i).containsIgnoreCase(search.getText().trim()))) rows.add(i); }
    list.updateContent(); list.repaint();
}
void Panel::paintListBoxItem(int r, Graphics& g, int w, int h, bool)
{
    if (!isPositiveAndBelow(r,rows.size())) return; const int id = rows[r]; const bool on = id == selectedId(); if (on) { g.setColour(blue); g.fillRoundedRectangle(0,1,float(w)-2,float(h)-2,3); }
    g.setColour(on ? Colour(0xff06121a) : white); g.setFont(look.text(15.f)); g.drawText(rowNo(id),10,0,36,h,Justification::centredLeft); g.setFont(look.text(17.f)); g.drawText(rowName(id),50,0,w-56,h,Justification::centredLeft);
}
void Panel::listBoxItemClicked(int r, const MouseEvent&) { pick(r); }
static String structWarn(const Engine& e, int a, int b) { String s; if (a != e.structure(0)) s = "A+B now structure " + String(e.structure(0)+1); if (b != e.structure(1)) s = "C+D now structure " + String(e.structure(1)+1); return s; }
void Panel::pick(int r) { if (!isPositiveAndBelow(r,rows.size())) return; const int id = rows[r]; if (tab==0) { if (id < Engine::kAllSounds) p.chooseSound(id); else p.chooseUser(id-Engine::kAllSounds); } else if (tab==1) p.choosePatch(id); else { const int a = e.structure(0), b = e.structure(1); p.remember(); e.setLayerWave(layer,id-2); const auto w = structWarn(e,a,b); if (w.isNotEmpty()) say(w); } refresh(); }
PopupMenu Panel::soundList()
{
    PopupMenu m; m.setLookAndFeel(&look); auto column = [&](const String& title, bool first) { if (!first) m.addColumnBreak(); m.addSectionHeader(title); };
    for (int i=0;i<Engine::kSounds;i++) { if (i%32==0) column("Sounds " + String(i+1) + "-" + String(i+32),i==0); m.addItem(i+1,String(i+1) + "  " + String(e.soundName(i)),true,!e.patchMode() && p.userIx<0 && e.sound()==i); }
    { int n = 0; for (int i=0;i<64;i++) if (e.hasSound(Engine::kSounds+i)) { if (n++%32==0) column(p.bankName.isEmpty() ? String("From your file") : p.bankName.substring(0,20),false); m.addItem(Engine::kSounds+i+1,"i" + String(i+1).paddedLeft('0',2) + "  " + String(e.soundName(Engine::kSounds+i)),true,!e.patchMode() && p.userIx<0 && e.sound()==Engine::kSounds+i); } }
    const bool wide = e.getBank().tones() > 0; const int n = p.userNames.size();                 // with a file open, patches go in side menus so the list fits a 14" screen
    auto patchItem = [&](PopupMenu& to, int i) { to.addItem(1001+i,String(i/8+1) + String(i%8+1) + "  " + (e.hasPatch(i) ? String(e.patchName(i)) : String("-")),e.hasPatch(i),e.patchMode() && e.patch()==i); };
    auto userItem = [&](PopupMenu& to, int i) { to.addItem(2001+i,"U" + String(i+1) + "  " + p.userNames[i],true,!e.patchMode() && p.userIx==i); };
    if (!wide) { if (e.patchesReady()) for (int i=0;i<Engine::kPatches;i++) { if (i%32==0) column("Patches " + String(i/8+1) + "1-" + String(i/8+4) + "8",false); patchItem(m,i); } }
    bool open = false; auto last = [&](const String& t) { if (!open) column(t,false); open = true; };
    if (wide && e.patchesReady()) { last("More"); PopupMenu s; s.setLookAndFeel(&look); for (int i=0;i<Engine::kPatches;i++) { if (i && i%32==0) s.addColumnBreak(); patchItem(s,i); } m.addSubMenu("Patches",s,true,nullptr,e.patchMode()); }
    if (n > 0 && (wide || n > 30)) { last("More"); PopupMenu s; s.setLookAndFeel(&look); for (int i=0;i<n;i++) { if (i && i%32==0) s.addColumnBreak(); userItem(s,i); } m.addSubMenu("Your presets",s,true,nullptr,!e.patchMode() && p.userIx>=0); } else if (n > 0) { last("Your presets"); for (int i=0;i<n;i++) userItem(m,i); }
    if (editing) { if (open) m.addSeparator(); last("Edit"); m.addItem(9000,"Rename this tone..."); } return m;
}
void Panel::choose(int id)
{
    if (id==9000) { openName(true); return; } int t; if (id>2000) { p.chooseUser(id-2001); t = 0; } else if (id>1000) { p.choosePatch(id-1001); t = 1; } else if (id>0) { p.chooseSound(id-1); t = 0; } else return; if (tab<2) setTab(t); else refresh();
}
void Panel::fileMenu()
{
    PopupMenu m; m.setLookAndFeel(&look); if (!e.isOpen()) m.addItem(5,"Load your D-110 ROMs..."); else { m.addItem(1,"Open a .syx file..."); m.addItem(2,"Save this sound as .syx..."); m.addSeparator(); m.addItem(3,"Save as your preset..."); if (!e.getBank().empty()) { m.addSeparator(); m.addItem(4,"Remove " + (p.bankName.isEmpty() ? String("the opened file") : p.bankName)); } }
    Component::SafePointer<Panel> s(this); m.showMenuAsync(PopupMenu::Options().withTargetComponent(&save),[s](int r) { if (!s) return; if (r==1) s->openFile(); else if (r==2) s->saveTone(); else if (r==3) s->openName(false); else if (r==4) { s->p.closeBank(); s->say("File removed"); s->rebuildRows(); s->refresh(); } else if (r==5) s->chooseRoms(); });
}
void Panel::openFile() { chooser = std::make_unique<FileChooser>("Open a D-110 file",File::getSpecialLocation(File::userDocumentsDirectory),"*.syx"); chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,[this](const FileChooser& c) { if (c.getResult() != File()) open(c.getResult()); }); }
void Panel::saveTone()
{
    auto n = String(e.toneName(e.part())).trim(); if (n.isEmpty()) n = "D-110 sound"; chooser = std::make_unique<FileChooser>("Save",File::getSpecialLocation(File::userDocumentsDirectory).getChildFile(File::createLegalFileName(n) + ".syx"),"*.syx"); const auto b = p.toneSysex();
    chooser->launchAsync(FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting,[this,b](const FileChooser& c) { auto f = c.getResult(); if (f==File()) return; if (!f.hasFileExtension("syx")) f = f.withFileExtension("syx"); say(f.replaceWithData(b.data(),b.size()) ? "File saved" : "Could not save"); });
}
bool Panel::open(const File& f)
{
    MemoryBlock m; if (f.getSize()>4000000 || !f.loadFileAsData(m)) { say("Could not open it"); return false; } const auto r = p.openSysex(m.getData(),m.getSize(),f.getFileNameWithoutExtension()); if (r==UnitProcessor::Nothing) { say("No D-110 sounds in it"); return false; }
    const auto& b = e.getBank(); say(r==UnitProcessor::OneOnPart ? "Loaded on part " + String(e.part()+1) : r==UnitProcessor::OneSound ? String("Sound loaded") : String(b.tones()) + " tones, " + String(b.patches()) + " patches"); setTab(e.patchMode() ? 1 : 0); return true;
}
void Panel::soundMenu()
{
    if (naming) { finishNaming(true); return; } if (!e.isOpen()) { chooseRoms(); return; } p.refreshUser(); Component::SafePointer<Panel> s(this); soundList().showMenuAsync(PopupMenu::Options().withTargetComponent(&lcdB).withStandardItemHeight(22),[s](int r) { if (r>0 && s) s->choose(r); });
}
void Panel::stepWave(int d) { if (!e.isOpen()) return; const int n = Engine::kWaves+2, a = e.structure(0), b = e.structure(1); p.remember(); e.setLayerWave(layer, (e.layerWave(layer)+2+d+n)%n-2); const auto w = structWarn(e,a,b); if (w.isNotEmpty()) say(w); refresh(); }
void Panel::finishNaming(bool ok) { if (!naming) return; naming = false; if (ok && renaming) { e.setToneName(nameBox.getText().toStdString()); say("Tone renamed"); } else if (ok) say(p.saveUser(nameBox.getText()) ? "Saved" : "Could not save"); renaming = false; if (tab==0) rebuildRows(); refresh(); }
void Panel::refresh()
{
    const bool open = e.isOpen(), synthWave = open && !e.layerSampled(layer); for (int i=0;i<7;i++) { knobs[i].setValue(e.get(layer,Engine::Field(i)), dontSendNotification); knobs[i].setEnabled(open && (i>2 || synthWave)); }
    lcdB.setBounds(368,20,open && e.patchMode() ? 318 : 586,76); if (!open) editing = false; { const bool wet = revOn.getToggleState(); revOn.setButtonText(wet ? "ON" : "OFF"); revTime.setEnabled(wet); revLevel.setEnabled(wet); revType.setEnabled(wet); revType.setAlpha(wet ? 1.f : .45f); } for (auto* c : mainOnly) c->setVisible(!editing); edit.setVisible(editing); editB.setButtonText(editing ? "MAIN" : "EDIT"); editB.setToggleState(editing,dontSendNotification); editB.setEnabled(open); for (int i=0;i<8;i++) { partB[i].setVisible(e.patchMode()); partB[i].setToggleState(i==e.part(),dontSendNotification); } if (editing) edit.refresh(layer);
    nameBox.setVisible(naming); save.setButtonText(naming ? "OK" : "FILE"); list.repaint(); for (auto* c : getChildren()) if (c != &aboutB) c->setInterceptsMouseClicks(!about, !about); repaint();
}
void Panel::timerCallback()
{
    if (messageTicks > 0 && --messageTicks == 0) repaint();
    String sig; for (int n=24;n<=84;n++) { bool d = false; for (int c=1;c<=16 && !d;c++) d = p.keys.isNoteOn(c,n); sig << (d ? '1' : '0'); if (d) lastKey = n; } sig << p.title() << (e.isOpen() ? "o" : "x") << p.params.getRawParameterValue("low")->load() << String(e.layerWave(layer)) << e.part() << (p.canUndo() ? "u" : "");
    if (sig != lastSig) { const bool list2 = sig.contains("o") != lastSig.contains("o"); lastSig = sig; if (list2) rebuildRows(); refresh(); }
}
void Panel::chooseRoms() { chooser = std::make_unique<FileChooser>("Choose your D-110 ROM folder or zip"); chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectDirectories, [this](const FileChooser& c) { if (c.getResult() != File()) filesDropped({c.getResult().getFullPathName()},0,0); }); }
void Panel::filesDropped(const StringArray& f, int, int) { if (e.isOpen()) for (auto& s : f) if (s.endsWithIgnoreCase(".syx")) { open(File(s)); return; } bool any = false; for (auto& s : f) any |= p.loadRoms(File(s)); say(e.isOpen() ? "ROMs loaded" : any ? "Still missing: " + String(e.missing()) : "No D-110 ROMs found there"); rebuildRows(); refresh(); }

// keyboard: C1 - C6
static bool isBlack(int n) { return String("010100101010")[((n%12)+12)%12] == '1'; }
Rectangle<float> Panel::keyBox(int n) const { int w = 0; for (int i=24;i<n;i++) if (!isBlack(i)) w++; const float s = 1242.f/36; return isBlack(n) ? Rectangle<float>(20+float(w)*s-11,684,20,58) : Rectangle<float>(20+float(w)*s,684,s-2,96); }
int Panel::keyAt(Point<float> q) const { for (int pass=0;pass<2;pass++) for (int n=24;n<=84;n++) if (isBlack(n) == (pass==0) && keyBox(n).contains(q)) return n; return -1; }
void Panel::mouseDown(const MouseEvent& m)
{
    if (about) { if (Rectangle<int>(430,452,420,34).contains(m.getPosition())) URL("https://ticcoross.gumroad.com/").launchInDefaultBrowser(); else showAbout(false); return; }
    unfocusAllComponents(); if (editing) return;
    if (!e.isOpen()) { if (Rectangle<int>(306,110,710,240).contains(m.getPosition())) chooseRoms(); return; }
    for (int l=0;l<4;l++) if (layerBox(l).contains(m.position)) { if (m.position.x > layerBox(l).getRight()-46) e.setLayerOn(l, !e.layerOn(l)); layer = l; refresh(); return; }
    mouseDrag(m);
}
void Panel::mouseDrag(const MouseEvent& m) { if (about || editing || !e.isOpen()) return; const int n = m.mouseDownPosition.y >= 684 ? keyAt(m.position) : -1; if (n == mouseKey) return; if (mouseKey >= 0) p.keys.noteOff(1,mouseKey,0); mouseKey = n; if (n >= 0) p.keys.noteOn(1,n,jlimit(.35f,1.f,(m.position.y-684)/(isBlack(n) ? 58.f : 96.f)+.25f)); }
void Panel::mouseUp(const MouseEvent&) { if (mouseKey >= 0) p.keys.noteOff(1,mouseKey,0); mouseKey = -1; }

void Panel::drawWave(Graphics& g)
{
    const Rectangle<float> box(306,110,710,240); Look::lcd(g,box,12,12); const float k = 3.95f; const Point<float> o { box.getCentreX()-168*k/2, box.getCentreY()-25*k }; RectangleList<float> d;
    if (!e.isOpen()) { Look::dots(d,"No D-110 ROM files yet",0,2,o,k); Look::dots(d,"Click here, or drop your",0,18,o,k); Look::dots(d,"ROM zip on this window",0,28,o,k); g.setColour(Colour(0xff17200a)); g.fillRectList(d); return; }
    const int w = e.layerWave(layer), lo = int(low.getValue()); const float slow = float(1<<lo); Look::dots(d, "Layer " + String::charToString(juce_wchar('A'+layer)) + ": " + String(e.waveName(w)) + (e.layerOn(layer) ? "" : " (off)"), 0, 1, o, k);
    const String left = lo ? String(1<<lo) + "x slower" : "Normal speed", right = "Key " + noteName(lastKey) + " " + String::charToString(juce_wchar(126)) + " " + noteName(lastKey-12*lo); Look::dots(d,left,0,43,o,k); Look::dots(d,right,168-right.length()*6+1,43,o,k);
    float v[168]; if (w >= 0) { int st,len; bool loop; e.waveRange(w,st,len,loop); auto& s = e.waveData(); float mx = 1e-4f; for (int i=0;i<jmin(len,1344);i++) mx = jmax(mx,std::abs(s[size_t(st+i)])); const float stepS = (len <= 2048 && loop ? 4.f : 8.f)/slow; for (int i=0;i<168;i++) { const float x = float(i)*stepS; const int j = int(x); const float f = x-float(j); v[i] = (s[size_t(st+j%len)]*(1-f)+s[size_t(st+(j+1)%len)]*f)/mx; } }
    else for (int i=0;i<168;i++) { const float t = float(i)/168.f*16.f/slow, f = t-std::floor(t); v[i] = w == Engine::SAW ? 2*f-1 : (f<.5f ? .9f : -.9f); }
    int last = roundToInt(25-v[0]*13); for (int i=0;i<168;i++) { const int y = jlimit(11,39,roundToInt(25-v[i]*13)), dir = y>last ? 1 : y<last ? -1 : 0; for (int q = last+dir;; q += dir) { d.addWithoutMerging({o.x+float(i)*k,o.y+float(q)*k,k*.88f,k*.88f}); if (q==y || dir==0) break; } last = y; }
    g.setColour(Colour(0xff17200a)); g.fillRectList(d);
}
void Panel::paint(Graphics& g)
{
    g.drawImage(metal, getLocalBounds().toFloat()); g.setColour(logo.isOver() ? Colour(0xff8fd2fa) : white); g.setFont(look.text(17.f,true)); g.drawText("Transistor Labs",20,28,260,20,Justification::centredLeft); g.setColour(blue); g.setFont(look.wideFont(36.f)); g.drawText("UNIT D110",19,50,272,42,Justification::centredLeft);
    { const bool pm = e.isOpen() && e.patchMode(); const int cols = pm ? 20 : 28; const Rectangle<float> r(368,20,pm ? 318.f : 586.f,76); Look::lcd(g,r,12,7); const float k = pm ? 2.38f : 3.18f; const Point<float> o { r.getCentreX()-float(cols*6)*k/2, r.getCentreY()-16*k/2 }; if (!naming) { g.setColour(Colour(0xff87a74c)); for (int i=0;i<cols;i++) for (int y : {0,9}) g.fillRect(o.x+float(i*6)*k,o.y+float(y)*k,4.88f*k,7.2f*k);
        String top = p.title(), sub; if (editing && !pm) top = (p.userIx >= 0 ? "U" + String(p.userIx+1) : String(e.sound()+1)) + ": " + String(e.toneName(0));
        if (messageTicks > 0) sub = message; else if (!e.isOpen()) sub = "Load your ROMs to play"; else if (pm) sub = "Part " + String(e.part()+1) + ": " + String(e.toneName(e.part())); else if (editing) sub = "Partial " + String::charToString(juce_wchar('A'+layer)) + ": " + String(e.waveName(e.layerWave(layer))); else if (p.userIx >= 0) sub = "Your preset"; else sub = "Sound " + String(e.sound()+1) + " of 128";
        RectangleList<float> d; Look::dots(d,top.substring(0,cols),0,0,o,k); Look::dots(d,sub.substring(0,cols),0,9,o,k); g.setColour(Colour(0xff17200a)); g.fillRectList(d); } }
    g.setColour(white); g.setFont(look.text(16.f)); g.drawText("32 voices",1030,76,110,20,Justification::centredLeft); g.drawText("v" UNIT_VERSION,1150,76,110,20,Justification::centredRight); if (editing) return;
    Look::well(g,{20,110,272,560}); drawWave(g); Look::well(g,{1030,110,230,290}); g.setColour(blue); g.setFont(look.wideFont(25.f)); g.drawText("LOW",1030,124,230,28,Justification::centred);
    const int lo = int(low.getValue()); g.setColour(white); g.setFont(look.text(18.f,true)); g.drawText(lo ? String(lo) + (lo>1 ? " octaves down" : " octave down") : "Normal pitch",1030,360,230,24,Justification::centred);
    for (int l=0;l<4;l++) { auto r = layerBox(l); const bool sel = l==layer, on = e.isOpen() && e.layerOn(l); ColourGradient c(Colour(0xff3a3c3f),0,r.getY(),Colour(0xff0c0d0e),0,r.getBottom(),false); c.addColour(.45,Colour(0xff17181a)); g.setGradientFill(c); g.fillRoundedRectangle(r,3); g.setColour(sel ? blue : Colour(0xff050505)); g.drawRoundedRectangle(r.reduced(1),3,2);
        g.setColour(sel ? blue : white); g.setFont(look.wideFont(30.f)); g.drawText(String::charToString(juce_wchar('A'+l)),r.withX(r.getX()+14).withWidth(36),Justification::centredLeft); if (!e.isOpen()) continue; g.setColour(white.withAlpha(on ? 1.f : .5f)); g.setFont(look.text(18.f,true)); g.drawText(e.waveName(e.layerWave(l)),r.withTrimmedLeft(58).withTrimmedRight(46).withHeight(46).translated(0,4),Justification::bottomLeft);
        g.setColour(Colour(0xffc3c8cb).withAlpha(on ? 1.f : .6f)); g.setFont(look.text(15.f)); g.drawText(e.layerSampled(l) ? "Sampled wave" : "Synth wave",r.withTrimmedLeft(58).withTrimmedTop(50).withHeight(20),Justification::centredLeft);
        const Rectangle<float> led = Rectangle<float>(12,12).withCentre({r.getRight()-24,r.getCentreY()-8}); g.setColour(on ? blue : Colour(0xff2a2d2f)); g.fillEllipse(led); g.setColour(Colours::black); g.drawEllipse(led,1); g.setColour(white); g.setFont(look.text(13.f)); g.drawText(on ? "ON" : "OFF",Rectangle<float>(40,16).withCentre({led.getCentreX(),r.getCentreY()+14}),Justification::centred); }
    const float gw = 926.f/3; const char* gt[3] = {"FILTER","ENVELOPE","REVERB"}; for (int i=0;i<3;i++) { Rectangle<float> r(306+float(i)*(gw+14),512,gw,158); Look::well(g,r); g.setColour(blue); g.setFont(look.wideFont(18.f)); g.drawText(gt[i],r.reduced(14,10).withHeight(30),Justification::centredLeft); if (i==0 && e.isOpen() && e.layerSampled(layer)) { g.setColour(white); g.setFont(look.text(15.f)); g.drawText("Synth waves only",r.reduced(14,10).withHeight(30),Justification::centredRight); } }
    auto cap = [&](Slider& s, const String& n) { const auto c = s.getBounds().toFloat().getCentreX(); const float a = s.isEnabled() ? 1.f : .5f; g.setFont(look.text(15.f)); g.setColour(white.withAlpha(a)); g.drawText(n,Rectangle<float>(80,18).withCentre({c,626}),Justification::centred); g.setColour(Colour(0xff6cc2f5).withAlpha(a)); g.drawText(s.isEnabled() ? String(int(s.getValue())) : String("-"),Rectangle<float>(80,18).withCentre({c,645}),Justification::centred); };
    for (auto& s : knobs) cap(s,s.getTitle()); cap(revTime,"Time"); cap(revLevel,"Level");
    for (int pass=0;pass<2;pass++) for (int n=24;n<=84;n++) if (isBlack(n) == (pass==1)) { bool d = false; for (int c=1;c<=16 && !d;c++) d = p.keys.isNoteOn(c,n); auto r = keyBox(n); g.setColour(d ? blue : pass ? Colour(0xff101214) : Colour(0xffe3e7ea)); g.fillRoundedRectangle(r.withTrimmedTop(-4),4); if (!pass && n%12==0) { g.setColour(Colour(0xff33383b)); g.setFont(look.text(15.f)); g.drawText(noteName(n),r.withTrimmedTop(70),Justification::centred); } }
    g.drawImage(metal, Rectangle<float>(20,676,1240,8), RectanglePlacement::stretchToFit);
}
void Panel::paintOverChildren(Graphics& g)
{
    if (editing) for (int l=0;l<4;l++) { const Rectangle<float> r(20.f+142.f*float(l),110,134,84); const bool sel = l==layer, on = e.layerOn(l); g.setColour(sel ? blue : Colour(0xff050505)); g.drawRoundedRectangle(r.reduced(1),3,2); g.setFont(look.wideFont(26.f)); g.setColour(sel ? blue : white); g.drawText(String::charToString(juce_wchar('A'+l)),r.withTrimmedLeft(12).withHeight(38).translated(0,3),Justification::centredLeft);
        g.setColour(white.withAlpha(on ? 1.f : .5f)); g.setFont(look.text(16.f,true)); g.drawText(e.waveName(e.layerWave(l)),r.withTrimmedLeft(12).withTrimmedTop(50).withHeight(22),Justification::centredLeft); const auto led = Rectangle<float>(12,12).withCentre({r.getRight()-17,r.getY()+21}); g.setColour(on ? blue : Colour(0xff2a2d2f)); g.fillEllipse(led); g.setColour(Colours::black); g.drawEllipse(led,1); g.setColour(white); g.setFont(look.text(13.f)); g.drawText(on ? "ON" : "OFF",Rectangle<float>(led.getX()-36,led.getY()-2,30,16),Justification::centredRight); }
    if (e.isOpen() && !naming) { Path q; const float ax = float(lcdB.getRight())-24, ay = 58; q.startNewSubPath(ax-5,ay-3); q.lineTo(ax,ay+3); q.lineTo(ax+5,ay-3); g.setColour(Colour(0xff17200a)); g.strokePath(q,PathStrokeType(2.4f)); }
    if (!about) return; g.setColour(Colours::black.withAlpha(.72f)); g.fillRect(getLocalBounds()); const Rectangle<float> r(390,210,500,380); { Graphics::ScopedSaveState st(g); g.reduceClipRegion(r.toNearestInt()); g.drawImage(metal,getLocalBounds().toFloat()); } g.setColour(Colour(0xff5c6063)); g.drawRoundedRectangle(r,5,1.5f);
    g.setColour(blue); g.setFont(look.wideFont(46.f)); g.drawText("UNIT D110",r.withHeight(60).translated(0,28),Justification::centred); g.setColour(white); g.setFont(look.text(18.f,true)); g.drawText("Version " UNIT_VERSION,r.withHeight(24).translated(0,94),Justification::centred); g.setFont(look.text(18.f)); g.drawText("Transistor Labs",r.withHeight(24).translated(0,122),Justification::centred);
    g.setFont(look.text(16.f)); g.drawFittedText("LA synthesis with the original output board modelled in SPICE.\nPlays your own D-110 ROM files. None are included.\nUses the mt32emu library (LGPL 2.1), modified.",Rectangle<int>(420,362,440,80),Justification::centred,4);
    g.setColour(blue); g.setFont(look.text(19.f,true)); g.drawText("ticcoross.gumroad.com",430,452,420,34,Justification::centred); g.setColour(white); g.setFont(look.text(16.f)); g.drawText("ticcoross@gmail.com",430,490,420,24,Justification::centred); g.setColour(Colour(0xffc3c8cb)); g.drawText("Click anywhere to close",430,546,420,24,Justification::centred);
}

UnitEditor::UnitEditor(UnitProcessor& p) : AudioProcessorEditor(p), panel(p) { addAndMakeVisible(panel); setResizable(true,true); getConstrainer()->setFixedAspectRatio(double(W)/H); setResizeLimits(800,500,2560,1600); setSize(1120,700); }
void UnitEditor::resized() { panel.setTransform(AffineTransform::scale(float(getWidth())/W, float(getHeight())/H)); panel.setBounds(0,0,W,H); }
