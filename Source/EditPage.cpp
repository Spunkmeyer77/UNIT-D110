#include "EditPage.h"
#include "PluginEditor.h"
using namespace juce;
static const Colour kBlue(0xff4db4f0), kWhite(0xfff2f4f5), kInk(0xff17200a);
const char* EditPage::randomNames[8] = {"New sound","Waves only","Envelopes only","Small changes","Partial A","Partial B","Partial C","Partial D"};
enum Format { Plain, Note, Signed50, Follow, OnOff, Signed7, BiasKey, Signed12 };
static const char* kFollow[17] = {"-1","-1/2","-1/4","0","1/8","1/4","3/8","1/2","5/8","3/4","7/8","1","5/4","3/2","2","s1","s2"};
static const char* kN[12] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
static String nn(int n) { return String(kN[n%12]) + String(n/12-1); }
struct EnvMap { std::vector<int> t, l; std::vector<const char*> tn, ln; };
static const EnvMap& envMap(int c) { static const EnvMap m[3] = { {{11,12,13,14},{15,16,17,18,19},{"T1","T2","T3","T4"},{"L0","L1","L2","Sus","End"}}, {{32,33,34,35,36},{37,38,39,40},{"T1","T2","T3","T4","T5"},{"L1","L2","L3","Sus"}}, {{49,50,51,52,53},{54,55,56,57},{"T1","T2","T3","T4","T5"},{"L1","L2","L3","Sus"}} }; return m[c]; }

EditPage::EditPage(UnitProcessor& pr, Look& lk) : p(pr), e(pr.engine), look(lk)
{
    auto btn = [&](TextButton& b, int arrow, std::function<void()> f) { b.getProperties().set("arrow",arrow); b.onClick = std::move(f); b.setWantsKeyboardFocus(false); addAndMakeVisible(b); };
    for (int l=0;l<4;l++) { parts[l].getProperties().set("blank",true); power[l].getProperties().set("clear",true); btn(parts[l],0,[this,l]{ if (onPartial) onPartial(l); }); btn(power[l],0,[this,l]{ p.remember(); e.setLayerOn(l,!e.layerOn(l)); edited(); }); parts[l].setTitle("Partial " + String::charToString(juce_wchar('A'+l))); power[l].setTitle(parts[l].getTitle() + " on or off"); }
    btn(wPrev,-1,[this]{ stepWave(-1); }); btn(wNext,1,[this]{ stepWave(1); }); wPrev.setTitle("Previous wave"); wNext.setTitle("Next wave");
    waveB.getProperties().set("clear",true); btn(waveB,0,[this]{ waveMenu(layer,&waveB); }); waveB.setTitle("Choose the wave from a list"); for (int l=0;l<4;l++) { nameB[l].getProperties().set("clear",true); btn(nameB[l],0,[this,l]{ waveMenu(l,&nameB[l]); }); nameB[l].setTitle("Choose the wave of partial " + String::charToString(juce_wchar('A'+l))); }
    btn(copy,0,[this]{ for (int o=0;o<58;o++) clip[size_t(o)] = e.raw(layer,o); clipFrom = layer; if (say) say("Partial " + String::charToString(juce_wchar('A'+layer)) + " copied"); edited(); });
    btn(paste,0,[this]{ if (clipFrom < 0) return; p.remember(); for (int o=0;o<58;o++) e.setRaw(layer,o,clip[size_t(o)]); edited(); });
    sustain.getProperties().set("two",true); btn(sustain,0,[this]{ e.setSustains(!e.sustains()); edited(); });
    for (int i=0;i<2;i++) { btn(sPrev[i],-1,[this,i]{ stepStructure(i,-1); }); btn(sNext[i],1,[this,i]{ stepStructure(i,1); }); sPrev[i].setTitle("Previous structure"); sNext[i].setTitle("Next structure"); }
    btn(random,0,[this]{ runRandom(); }); randomMode.getProperties().set("down",true); btn(randomMode,0,[this]{ PopupMenu m; m.setLookAndFeel(&look); for (int i=0;i<8;i++) m.addItem(i+1,randomNames[i],true,i==mode); m.showMenuAsync(PopupMenu::Options().withTargetComponent(randomMode),[this](int r){ if (r>0) { mode = r-1; if (say) say("Random: " + String(randomNames[mode])); edited(); } }); }); randomMode.setTitle("Choose what RANDOM changes");
    btn(undo,0,[this]{ if (p.undoLast()) { if (say) say("Undone"); edited(); } });

    auto K = [&](int c, int r, int s, int n, int o, const char* nm, int f = Plain, bool synth = false) { Knob k { c,r,s,n,o,nm,f,synth,std::make_unique<Slider>() }; auto* sl = k.s.get(); sl->setSliderStyle(Slider::RotaryHorizontalVerticalDrag); sl->setTextBoxStyle(Slider::NoTextBox,true,0,0); sl->setRange(0,Engine::maxRaw(o),1); sl->setTitle(nm); sl->setWantsKeyboardFocus(false); sl->onValueChange = [this,sl,o]{ e.setRaw(layer,o,int(sl->getValue())); edited(); }; addAndMakeVisible(sl); knobs.push_back(std::move(k)); };
    K(0,0,0,6,0,"Coarse",Note); K(0,0,1,6,1,"Fine",Signed50); K(0,0,2,6,2,"Key follow",Follow); K(0,0,3,6,3,"Bender",OnOff); K(0,0,4,6,6,"Width",Plain,true); K(0,0,5,6,7,"Width velo",Signed7,true);
    K(0,1,0,6,8,"Env depth"); K(0,1,1,6,9,"Env velo"); K(0,1,2,6,10,"Time key"); K(0,1,3,6,20,"LFO rate"); K(0,1,4,6,21,"LFO depth"); K(0,1,5,6,22,"LFO mod");
    K(1,0,0,5,23,"Cutoff"); K(1,0,1,5,24,"Reso"); K(1,0,2,5,25,"Key follow",Follow); K(1,0,3,5,26,"Bias key",BiasKey); K(1,0,4,5,27,"Bias level",Signed7); K(1,1,0,4,28,"Env depth"); K(1,1,1,4,29,"Env velo"); K(1,1,2,4,30,"Depth key"); K(1,1,3,4,31,"Time key");
    K(2,0,0,4,41,"Level"); K(2,0,1,4,42,"Velocity",Signed50); K(2,0,2,4,47,"Time key"); K(2,0,3,4,48,"Time velo"); K(2,1,0,4,43,"Bias 1 key",BiasKey); K(2,1,1,4,44,"Bias 1 lvl",Signed12); K(2,1,2,4,45,"Bias 2 key",BiasKey); K(2,1,3,4,46,"Bias 2 lvl",Signed12);
    for (int c=0;c<3;c++) { envs.add(new Env(*this,c)); addAndMakeVisible(envs.getLast()); const auto& m = envMap(c); int slot = 0; auto N = [&](int o, const char* cap, int zero) { auto* n = nums.add(new Num()); n->col=c; n->slot=slot++; n->offset=o; n->zero=zero; n->cap=cap; n->setTitle(cap); n->get=[this,o]{ return e.raw(layer,o); }; n->put=[this,o]{ return [this,o](int v){ e.setRaw(layer,o,jlimit(0,100,v)); edited(); }; }();
            n->setFont(look.text(16.f)); n->setJustificationType(Justification::centred); n->setColour(Label::textColourId,Colour(0xff6cc2f5)); n->setColour(Label::backgroundColourId,Colour(0xff0a0b0b)); n->setColour(Label::outlineColourId,Colour(0xff6b7073)); n->setColour(Label::textWhenEditingColourId,kWhite); n->setColour(Label::backgroundWhenEditingColourId,Colour(0xff0a0b0b)); n->setBorderSize({0,0,0,0});
            n->onTextChange=[this,n]{ e.setRaw(layer,n->offset,jlimit(0,100,n->getText().getIntValue()+n->zero)); edited(); }; addAndMakeVisible(n); };
        for (size_t i=0;i<m.t.size();i++) N(m.t[i],m.tn[i],0); for (size_t i=0;i<m.l.size();i++) N(m.l[i],m.ln[i],c==0 ? 50 : 0); }
}
EditPage::~EditPage() = default;
void EditPage::resized()
{
    for (int l=0;l<4;l++) { parts[l].setBounds(20+l*142,0,134,84); power[l].setBounds(20+l*142+66,2,64,38); }
    waveB.setBounds(56,94,134,56); for (int l=0;l<4;l++) nameB[l].setBounds(20+l*142,44,134,40); wPrev.setBounds(20,94,32,56); wNext.setBounds(194,94,32,56); copy.setBounds(232,94,58,56); paste.setBounds(296,94,58,56); sustain.setBounds(360,94,66,56); random.setBounds(432,94,70,56); randomMode.setBounds(502,94,20,56); undo.setBounds(528,94,52,56);
    for (int i=0;i<2;i++) { auto b = structBox(i).toNearestInt(); sPrev[i].setBounds(b.getRight()-120,10,36,28); sNext[i].setBounds(b.getRight()-48,10,36,28); }
    for (auto* v : envs) { auto c = column(v->col); v->setBounds(Rectangle<float>(c.getX()+14,c.getY()+44,376,190).toNearestInt()); }
    for (auto* n : nums) { auto c = column(n->col); const float w = (376.f-32)/9; n->setBounds(Rectangle<float>(c.getX()+14+float(n->slot)*(w+4),c.getY()+258,w,30).toNearestInt()); }
    for (auto& k : knobs) { auto c = column(k.col); const float w = 376.f/float(k.slots); k.s->setBounds(Rectangle<float>(50,50).withCentre({c.getX()+14+w*(float(k.slot)+.5f), c.getY()+ (k.row ? 442.f : 342.f)}).toNearestInt()); }
}
String EditPage::show(int f, int v) const
{
    auto sg = [](int x) { return (x>0 ? "+" : "") + String(x); };
    switch (f) { case Note: return nn(v+24); case Signed50: return sg(v-50); case Follow: return kFollow[jlimit(0,16,v)]; case OnOff: return v ? "On" : "Off"; case Signed7: return sg(v-7); case BiasKey: return (v<64 ? "<" : ">") + nn(33+(v&63)); case Signed12: return sg(v-12); default: return String(v); }
}
void EditPage::refresh(int l)
{
    layer = l; const bool open = e.isOpen(), sampled = open && e.layerSampled(l); for (auto& k : knobs) { k.s->setValue(open ? e.raw(l,k.offset) : 0,dontSendNotification); k.s->setEnabled(open && !dim(k.col) && !(k.synthOnly && sampled)); }
    for (auto* n : nums) { if (!n->isBeingEdited()) n->setText(open ? String(e.raw(l,n->offset)-n->zero) : String("-"),dontSendNotification); n->setEnabled(open && !dim(n->col)); n->setAlpha(dim(n->col) ? .4f : 1.f); }
    sustain.setButtonText(open && !e.sustains() ? "SUSTAIN|Off" : "SUSTAIN|On"); paste.setEnabled(clipFrom >= 0); undo.setEnabled(p.canUndo()); random.setTitle("Random: " + String(randomNames[mode])); repaint();
}
void EditPage::runRandom() { if (!e.isOpen()) return; p.remember(); rng.setSeedRandomly(); e.randomise(Engine::RandomMode(mode),uint32_t(rng.nextInt())); if (mode >= 4 && onPartial) onPartial(mode-4); if (say) say("Random: " + String(randomNames[mode])); edited(); }
void EditPage::stepWave(int d) { if (!e.isOpen()) return; p.remember(); if (!e.layerSampled(layer)) e.setRaw(layer,4,e.raw(layer,4)&1 ? 0 : 1); else { const int w = (e.layerWave(layer)+d+256)%256; e.setRaw(layer,5,w&127); e.setRaw(layer,4,w>127 ? 2 : 0); } edited(); }
PopupMenu EditPage::waveList(int l) const
{
    PopupMenu m; m.setLookAndFeel(&look); const int now = e.layerWave(l); int n = 0; auto add = [&](int id, const String& t, bool on) { if (n && n%33==0) m.addColumnBreak(); m.addItem(id,t,true,on); n++; };
    add(1,"Square",now==Engine::SQUARE); add(2,"Sawtooth",now==Engine::SAW); for (int w=0;w<Engine::kWaves;w++) add(w+3,String(w+1) + "  " + String(e.waveName(w)),w==now); return m;
}
void EditPage::waveMenu(int l, Component* target)
{
    if (!e.isOpen()) return; if (onPartial) onPartial(l); Component::SafePointer<EditPage> s(this);
    waveList(l).showMenuAsync(PopupMenu::Options().withTargetComponent(target).withStandardItemHeight(22),[s,l](int r) { if (r>0 && s) s->chooseWave(l, r==1 ? int(Engine::SQUARE) : r==2 ? int(Engine::SAW) : r-3); });
}
void EditPage::chooseWave(int l, int w)
{
    if (!e.isOpen()) return; const int a = e.structure(0), b = e.structure(1); p.remember(); e.setLayerWave(l,w); if (say) { if (a != e.structure(0)) say("A+B now structure " + String(e.structure(0)+1)); else if (b != e.structure(1)) say("C+D now structure " + String(e.structure(1)+1)); } edited();
}
void EditPage::paintOverChildren(Graphics& g)
{
    if (!e.isOpen()) return; auto arrow = [&](float x, float y, Colour c) { Path q; q.startNewSubPath(x-4.5f,y-2.5f); q.lineTo(x,y+2.5f); q.lineTo(x+4.5f,y-2.5f); g.setColour(c); g.strokePath(q,PathStrokeType(2.f)); };
    arrow(179,122,kInk); for (int l=0;l<4;l++) arrow(20.f+142.f*float(l)+117,61,kWhite);
}
void EditPage::stepStructure(int i, int d) { if (!e.isOpen()) return; p.remember(); e.setStructure(i,e.structure(i)+d); if (say) say("Structure " + String(i ? "C+D" : "A+B") + ": " + String(e.structure(i)+1)); edited(); }
void EditPage::drawStructure(Graphics& g, int i) const
{
    const auto b = structBox(i); Look::well(g,b); g.setColour(kBlue); g.setFont(look.wideFont(16.5f)); g.drawText(i ? "STRUCTURE C+D" : "STRUCTURE A+B",b.reduced(12,10).withHeight(28),Justification::centredLeft);
    const Rectangle<float> scr(b.getX()+12,46,b.getWidth()-24,94); Look::lcd(g,scr,6,6); if (!e.isOpen()) return; const int s = e.structure(i), m = Engine::structureMix(s);
    g.setColour(kWhite); g.setFont(look.text(18.f,true)); g.drawText(String(s+1),Rectangle<float>(b.getRight()-84,10,36,28),Justification::centred);
    const float k = 1.95f; const Point<float> o { scr.getCentreX() - (m==3 ? 53.f : 65.f)*k, scr.getCentreY()-20*k }; Path l; auto P = [&](float x, float y) { return Point<float>(o.x+x*k,o.y+y*k); }; auto line = [&](std::initializer_list<Point<float>> q) { bool f = true; for (auto& z : q) { if (f) l.startNewSubPath(z); else l.lineTo(z); f = false; } }; auto box = [&](float x, float y, float w, float h) { l.addRectangle(o.x+x*k,o.y+y*k,w*k,h*k); }; RectangleList<float> d;
    auto T = [&](const char* t, int x, int y) { Look::dots(d,t,x,y,o,k); }; box(22,1.5f,16,13); box(22,25.5f,16,13); T(i ? "C" : "A",4,4); T(i ? "D" : "B",4,28); T(Engine::structureSampled(s,0) ? "P" : "S",28,5); T(Engine::structureSampled(s,1) ? "P" : "S",28,29);
    if (m==3) { line({P(38,8),P(92,8)}); line({P(38,32),P(92,32)}); T("L",96,4); T("R",96,28); }
    else if (m==0) { line({P(38,8),P(58,8),P(58,20)}); line({P(38,32),P(58,32),P(58,20),P(92,20)}); T("MIX",96,16); }
    else { line({P(38,8),P(56,8),P(56,13.5f)}); line({P(38,32),P(56,32),P(56,26.5f)}); box(47.5f,13.5f,17,13); T("R",54,17); if (m==2) { line({P(64.5f,20),P(92,20)}); T("RING",96,16); } else { line({P(56,8),P(78,8),P(78,20)}); line({P(64.5f,20),P(92,20)}); T("MIX",96,11); T("+RING",96,21); } }
    g.setColour(kInk); g.strokePath(l,PathStrokeType(2.f)); g.fillRectList(d);
}
void EditPage::paint(Graphics& g)
{
    const Rectangle<float> scr(56,94,134,56); Look::lcd(g,scr,6,6); if (e.isOpen()) { RectangleList<float> d; const float k = 2.05f; const Point<float> o { scr.getX()+13, scr.getCentreY()-8.5f*k }; const int w = e.layerWave(layer); Look::dots(d,e.waveName(w),0,0,o,k); Look::dots(d,w>=0 ? "Wave " + String(w+1) : String("Synth"),0,10,o,k); g.setColour(kInk); g.fillRectList(d); }
    for (int i=0;i<2;i++) drawStructure(g,i); const char* ti[3] = {"PITCH","FILTER","VOLUME"};
    for (int c=0;c<3;c++) { const auto r = column(c); Look::well(g,r); g.setColour(kBlue); g.setFont(look.wideFont(19.f)); g.drawText(ti[c],r.reduced(14,10).withHeight(24),Justification::centredLeft); if (c==1 && e.isOpen() && e.layerSampled(layer)) { g.setColour(kWhite); g.setFont(look.text(15.f)); g.drawText("Synth waves only",r.reduced(14,10).withHeight(24),Justification::centredRight); } }
    for (auto* n : nums) { g.setColour(kWhite.withAlpha(dim(n->col) ? .5f : 1.f)); g.setFont(look.text(13.5f)); g.drawText(n->cap,n->getBounds().toFloat().withHeight(16).translated(0,-18).expanded(6,0),Justification::centred); }
    for (auto& k : knobs) { const auto c = k.s->getBounds().toFloat().getCentre(); const float a = k.s->isEnabled() ? 1.f : .5f; g.setColour(kWhite.withAlpha(a)); g.setFont(look.text(13.5f)); g.drawText(k.name,Rectangle<float>(76,16).withCentre({c.x,c.y-34}),Justification::centred); g.setColour(Colour(0xff6cc2f5).withAlpha(a)); g.setFont(look.text(14.5f)); g.drawText(k.s->isEnabled() ? show(k.format,int(k.s->getValue())) : String("-"),Rectangle<float>(70,16).withCentre({c.x,c.y+34}),Justification::centred); }
}

std::vector<EditPage::Env::Pt> EditPage::Env::points(Path* path) const
{
    std::vector<Pt> v; const bool pi = col==0; const auto& m = envMap(col); auto g = [&](int o_) { return float(o.e.raw(o.layer,o_)); }; const float W = 360, st = W/(pi ? 5.6f : 6.6f); auto y = [](float l) { return 151.f - l*1.28f; }; auto tx = [&](float t) { return 8 + t/100*(st-10); };
    float x = 14; if (pi) v.push_back({x,y(g(m.l[0])),0,-1,m.l[0]}); if (path) path->startNewSubPath(x, pi ? v[0].y : y(0)); const size_t n = m.t.size();
    for (size_t i=0;i<n;i++) { float x0 = x; const bool last = i==n-1; if (last) { x = jmax(x+18, W-14-st); if (path) path->lineTo(x,v.back().y); x0 = x; } x += tx(g(m.t[i])); const int li = pi ? m.l[i+1] : last ? -1 : m.l[i]; const float yy = li<0 ? y(0) : y(g(li)); if (path) path->lineTo(x,yy); v.push_back({x,yy,x0,m.t[i],li}); }
    return v;
}
void EditPage::Env::paint(Graphics& g)
{
    Look::lcd(g,getLocalBounds().toFloat(),8,8); if (!o.e.isOpen()) return; const bool off = o.dim(col); g.setOrigin(8,8); g.setColour(Colour(0xff7e9d45)); for (float y : {23.f,87.f,151.f}) g.fillRect(6.f,y,348.f,1.f);
    Path q; auto v = points(&q); g.setColour(kInk.withAlpha(off ? .3f : 1.f)); g.strokePath(q,PathStrokeType(2.5f)); if (!off) for (auto& z : v) { g.setColour(Colour(0xff93b356)); g.fillRect(Rectangle<float>(14,14).withCentre({z.x,z.y})); g.setColour(kInk); g.fillRect(Rectangle<float>(10,10).withCentre({z.x,z.y})); }
}
void EditPage::Env::mouseDown(const MouseEvent& m) { grab = -1; if (o.dim(col)) return; float best = 22; auto v = points(nullptr); for (int i=int(v.size())-1;i>=0;i--) { const float d = m.position.translated(-8,-8).getDistanceFrom({v[size_t(i)].x,v[size_t(i)].y}); if (d < best) { best = d; grab = i; } } }
void EditPage::Env::mouseDrag(const MouseEvent& m)
{
    if (grab < 0) return; const auto z = points(nullptr)[size_t(grab)]; const float st = 360/(col==0 ? 5.6f : 6.6f); const auto q = m.position.translated(-8,-8);
    if (z.t >= 0) o.e.setRaw(o.layer,z.t,jlimit(0,100,roundToInt((q.x-z.x0-8)/(st-10)*100))); if (z.l >= 0) o.e.setRaw(o.layer,z.l,jlimit(0,100,roundToInt((151-q.y)/1.28f))); o.edited();
}
