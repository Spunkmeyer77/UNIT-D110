#include "../Source/Engine.h"
#include <cstdio>
#include <cmath>
#include <fstream>
#include <iterator>
#include <chrono>
static std::vector<uint8_t> rd(const std::string& p){std::ifstream f(p,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
static double hz(const std::vector<float>& x,double fs){int N=int(x.size())/2;int L0=-1;std::vector<double>a(size_t(N),0.);double mx=0;for(int L=0;L<N;L+=1){double s=0;for(int i=0;i<N;i+=3)s+=x[size_t(i)]*x[size_t(i+L)];a[size_t(L)]=s;if(L0<0&&s<0)L0=L;if(L0>=0&&s>mx)mx=s;}for(int L=L0;L<N-1;L++)if(a[size_t(L)]>.93*mx&&a[size_t(L)]>=a[size_t(L+1)]){double y0=a[size_t(L-1)],y1=a[size_t(L)],y2=a[size_t(L+1)];return fs/(L+(y0-y2)/(2*(y0-2*y1+y2)));}return 0;}
int main(int c,char**v){std::string d=c>1?v[1]:".";Engine e;for(auto n:{"tone.bin","pcmA.bin","pcmB.bin","rev.bin","fac/D110ORIG.SYX"}){auto b=rd(d+"/"+n);e.addRom(b.data(),b.size());}
 printf("missing: '%s' patches %d open %d\n",e.missing().c_str(),e.patchesReady(),e.open());int bad=0;
 for(double fs:{44100.,48000.,96000.}){e.prepare(fs);std::vector<float>l(512),r(512);auto run=[&](double sec,std::vector<float>*o){double p=0;for(int i=0;i<int(sec*fs/512);i++){e.render(l.data(),r.data(),512);for(auto x:l){p=std::max(p,(double)std::fabs(x));if(o)o->push_back(x);}}return p;};
  if(fs==48000.){int silent=0;double mx=0;auto t0=std::chrono::steady_clock::now();for(int i=0;i<128;i++){e.selectSound(i);run(.05,0);e.midi(0,0x90,60,100);double p=run(.8,0);e.midi(0,0x80,60,0);run(.1,0);mx=std::max(mx,p);if(p<.004){silent++;printf("quiet %s %.4f\n",e.soundName(i).c_str(),p);}}
   double el=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();printf("sounds: silent %d, max peak %.3f, cpu %.1f%%\n",silent,mx,100*el/(128*.95));bad+=silent;silent=0;
   for(int i=0;i<64;i++){e.selectPatch(i);run(.05,0);for(int n:{40,52,64,76})e.midi(0,0x90,uint8_t(n),100);double p=run(.6,0);for(int n:{40,52,64,76})e.midi(0,0x80,uint8_t(n),0);run(.1,0);mx=std::max(mx,p);if(p<.004){silent++;printf("quiet patch %d\n",i);}}printf("patches: silent %d, max peak %.3f\n",silent,mx);bad+=silent;
   for(int i:{0,30,32,38,40,44,48,63})printf("  patch %d%d: %s\n",i/8+1,i%8+1,e.patchName(i).c_str());}
  e.selectSound(8);e.reverbLevel=0;for(int k=1;k<4;k++)e.setLayerOn(k,false);e.setLayerWave(0,75);run(.1,0);for(int o=0;o<4;o++){e.low=o;e.midi(0,0x90,72,100);run(.4,0);std::vector<float>s;run(.35,&s);e.midi(0,0x80,72,0);run(.5,0);printf("fs %.0f wave %s LOW %d: %.2f Hz\n",fs,e.waveName(e.layerWave(0)).c_str(),o,hz(s,fs));}e.low=0;}
 for(int l=0;l<4;l++)for(int w:{-1,-2,5,200}){e.setLayerWave(l,w);if(e.layerWave(l)!=w||!e.layerOn(l)){bad++;printf("wave set failed %d %d\n",l,w);}}
 for(int f=0;f<Engine::numFields;f++)for(int x:{0,37,100}){e.set(1,Engine::Field(f),x);int g=e.get(1,Engine::Field(f));if(std::abs(g-x)>3){bad++;printf("field %d set %d got %d\n",f,x,g);}}
{e.prepare(48000);std::vector<float>l(512),r(512);auto run=[&](double sec){double p=0;for(int i=0;i<int(sec*48000/512);i++){e.render(l.data(),r.data(),512);for(auto x:l)p=std::max(p,(double)std::fabs(x));}return p;};int quiet=0;double mx=0,av=0;e.selectSound(0);const int N=400;for(int i=0;i<N;i++){e.randomise(Engine::RandomAll,uint32_t(i));for(int l2=0;l2<4;l2++)for(int o=0;o<58;o++)if(e.raw(l2,o)>Engine::maxRaw(o))bad++;run(.03);e.midi(0,0x90,60,100);double p=run(1.3);e.midi(0,0x80,60,0);run(.15);mx=std::max(mx,p);av+=p/N;if(p<.02)quiet++;}printf("random: %d of %d too quiet, average peak %.3f, max %.3f\n",quiet,N,av,mx);if(quiet>N/50)bad++;
 for(int m=1;m<8;m++){e.selectSound(4);for(int k=0;k<20;k++){e.randomise(Engine::RandomMode(m),uint32_t(k*7+m));run(.02);}e.midi(0,0x90,60,100);double p=run(.6);e.midi(0,0x80,60,0);run(.2);printf("  random mode %d peak %.3f\n",m,p);}
 e.selectPatch(48);for(int q=0;q<8;q++){e.setPart(q);if(e.toneName(q).empty())bad++;}e.setPart(3);std::string before=e.toneName(2);e.setToneName("My Tone");run(.05);if(e.toneName(3)!="My Tone"||e.toneName(2)!=before){bad++;printf("part edit failed\n");}
 // editing part 2 must be heard: silence every partial of parts 1 and 2, the note has to go quiet
 run(3);for(int q=0;q<2;q++){e.setPart(q);for(int l2=0;l2<4;l2++)e.setRaw(l2,41,0);}run(.05);e.midi(0,0x90,60,100);double p=run(.5);e.midi(0,0x80,60,0);printf("patch with parts 1+2 turned down: %.4f\n",p);if(p>.01)bad++;}
 printf(bad?"FAIL %d\n":"ALL OK\n",bad);return bad;}
