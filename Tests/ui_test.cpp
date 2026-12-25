#if __linux__
#include <dlfcn.h>
static void quietX(){ using H=int(*)(void*,void*); if(void*l=dlopen("libX11.so.6",RTLD_NOW|RTLD_GLOBAL)) if(auto f=reinterpret_cast<H(*)(H)>(dlsym(l,"XSetErrorHandler"))) f([](void*,void*){return 0;}); }   // xvfb has no window manager
#else
static void quietX(){}
#endif
#include "../Source/PluginEditor.h"
using namespace juce;
static void shot(Component& c, const String& f, float s=1.f){auto i=c.createComponentSnapshot(c.getLocalBounds(),true,s);File o(f);o.deleteFile();FileOutputStream st(o);PNGImageFormat().writeImageToStream(i,st);}
int main(int c,char**v){ScopedJuceInitialiser_GUI gui;quietX();String d=c>1?v[1]:".";auto out=String(c>2?v[2]:"/tmp/");int bad=0;auto ok=[&](bool b,const char*n){if(!b)bad++;printf("%s %s\n",b?"ok  ":"FAIL",n);};
 UnitProcessor::appFolder().deleteRecursively();
 {UnitProcessor p;UnitEditor e(p);shot(e,out+"ui_empty.png");ok(!p.engine.isOpen(),"starts without ROMs");AudioBuffer<float>b(2,512);MidiBuffer m;p.prepareToPlay(48000,512);p.processBlock(b,m);
  ok(p.loadRoms(File(d+"/ROLAND_D110.zip")),"finds ROMs in the user's zip-in-zip");ok(p.engine.isOpen(),"engine opens");ok(!p.engine.patchesReady(),"no patches yet");p.loadRoms(File(d+"/patches.zip"));ok(p.engine.patchesReady(),"finds the factory patches");}
 {UnitProcessor p;ok(p.engine.isOpen()&&p.engine.patchesReady(),"remembers ROMs next time");UnitEditor e(p);AudioBuffer<float>b(2,512);auto run=[&](int n,MidiBuffer m={}){float x=0;for(int i=0;i<n;i++){b.clear();p.processBlock(b,m);m.clear();x=jmax(x,b.getMagnitude(0,512));}return x;};p.prepareToPlay(48000,512);
  auto on=[&](int n){MidiBuffer m;m.addEvent(MidiMessage::noteOn(1,n,(uint8)100),0);return m;};auto off=[&](int n){MidiBuffer m;m.addEvent(MidiMessage::noteOff(1,n),0);return m;};
  p.chooseSound(4);ok(run(30,on(60))>.01f,"plays a sound");run(200,off(60));ok(run(20)<.001f,"note stops");
  p.choosePatch(48);ok(run(30,on(60))>.01f,"plays a patch");run(5,off(60));p.chooseSound(84);p.engine.setLayerWave(1,57);p.engine.set(1,Engine::Release,33);p.params.getParameter("low")->setValueNotifyingHost(.4f);ok(p.saveUser("My Bass"),"saves a preset");MemoryBlock st;p.getStateInformation(st);
  UnitProcessor q;q.setStateInformation(st.getData(),(int)st.getSize());ok(q.engine.sound()==84&&q.engine.layerWave(1)==57&&q.engine.get(1,Engine::Release)==33&&q.params.getRawParameterValue("low")->load()==2.f,"project recall");ok(q.title()=="U1: My Bass","preset recall");
  p.keys.noteOn(1,36,1.f);run(4);e.setSize(1280,800);e.panel.setLayer(1);shot(e,out+"ui_main.png");e.panel.setLayer(0);p.choosePatch(48);e.panel.setTab(1);shot(e,out+"ui_patch.png");e.panel.showAbout(true);shot(e,out+"ui_about.png");e.panel.showAbout(false);
  auto&ed=e.panel.editPage();p.engine.setPart(2);e.panel.setEditing(true);shot(e,out+"ui_edit_patch.png");p.engine.setPart(2);p.engine.setRaw(1,53,77);p.engine.setToneName("Edited 3");MemoryBlock s2;p.getStateInformation(s2);UnitProcessor q2;q2.setStateInformation(s2.getData(),(int)s2.getSize());ok(q2.engine.patchMode()&&q2.engine.toneName(2)=="Edited 3"&&q2.engine.part()==2&&q2.engine.raw(1,53)==77,"recalls an edited part of a patch");
  p.chooseSound(64);e.panel.setLayer(0);shot(e,out+"ui_edit.png");{auto M=ed.waveList(0);int n=0,tick=0;for(PopupMenu::MenuItemIterator i(M);i.next();){n++;tick+=i.getItem().isTicked;}ok(n==258&&tick==1,"wave list has every wave, one ticked");bool g=true;for(int l=0;l<4;l++)for(int w:{-2,-1,0,32,127,128,255}){ed.chooseWave(l,w);g&=p.engine.layerWave(l)==w;}ok(g,"any wave on any partial");for(int z=0;z<28;z++)p.undoLast();e.setSize(1120,700);e.addToDesktop(ComponentPeer::windowIsTemporary);e.setVisible(true);
 ed.waveMenu(1,&ed.random);MessageManager::getInstance()->runDispatchLoopUntil(300);auto&dt=Desktop::getInstance();for(int i=0;i<dt.getNumComponents();i++){auto*k=dt.getComponent(i);std::cout<<"     menu "<<k->getBounds().toString()<<std::endl;auto im=k->createComponentSnapshot(k->getLocalBounds(),true,1.f);File f("/tmp/menu_unit.png");f.deleteFile();FileOutputStream o(f);PNGImageFormat().writeImageToStream(im,o);}PopupMenu::dismissAllActiveMenus();MessageManager::getInstance()->runDispatchLoopUntil(200);e.removeFromDesktop();}
auto t0=p.engine.toneData(0);ed.random.triggerClick();ed.runRandom();ok(p.engine.toneData(0)!=t0,"random changes the sound");ok(run(60,on(60))>.004f,"random sound plays");run(5,off(60));e.panel.setLayer(2);shot(e,out+"ui_edit_random.png");while(p.undoLast());ok(p.engine.toneData(0)==t0,"undo brings the old sound back");}
 printf("%s\n",bad?"FAILED":"ALL OK");return bad;}
