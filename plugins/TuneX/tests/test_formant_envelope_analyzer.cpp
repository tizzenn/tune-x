#include "../src/dsp/FormantEnvelopeAnalyzer.h"
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>\n#include <initializer_list>
namespace { constexpr float Pi=3.14159265358979323846f,Rate=16000;
std::vector<float> vowel(float sampleRate=Rate){std::vector<float> out(2048);std::uint32_t state=0x2468ACE1u;float y1[3]{},y2[3]{};float hz[3]={700,1300,2700},radius[3]={0.94f,0.94f,0.92f};for(int i=0;i<2048;++i){state=state*1664525u+1013904223u;float x=float((state>>8)&0x00FFFFFFu)/8388607.5f-1;x*=0.12f;for(int f=0;f<3;++f){float angle=2*Pi*hz[f]/sampleRate,a1=2*radius[f]*std::cos(angle),a2=-radius[f]*radius[f],y=x+a1*y1[f]+a2*y2[f];y2[f]=y1[f];y1[f]=y;x=y;}out[i]=x;}return out;} }
int main(){int failures=0;auto check=[&](bool ok,const char* s){std::printf("%s %s\n",ok?"PASS":"FAIL",s);if(!ok)++failures;};tunex::FormantEnvelopeAnalyzer a;auto x=vowel();auto r=a.process(x.data(),int(x.size()),Rate,0.95f,8192);std::printf("LPC_DEBUG valid=%d count=%d rms=%.6f conf=%.4f\\n",r.valid,r.formantCount,r.rms,r.confidence);for(int d=0;d<r.formantCount;++d)std::printf("LPC_DEBUG %.1fHz bw=%.1f prom=%.3f\\n",r.formants[d].frequencyHz,r.formants[d].bandwidthHz,r.formants[d].prominenceDb);check(r.valid&&r.formantCount>=2,"finds multiple broad resonances in synthetic voiced frame");check(r.centerSample==8192&&r.rms>0.001f,"preserves source-time timestamp and level metadata");bool f1=false,f2=false,f3=false;for(int i=0;i<r.formantCount;++i){float hz=r.formants[i].frequencyHz;f1|=std::fabs(hz-700)<220;f2|=std::fabs(hz-1300)<300;f3|=std::fabs(hz-2700)<500;check(r.formants[i].bandwidthHz>=40&&r.formants[i].bandwidthHz<=1200&&r.formants[i].confidence>=0&&r.formants[i].confidence<=1,"returns bounded bandwidth and confidence");}
 check(f1&&f2&&f3,"resonance candidates remain near three synthetic vocal peaks");
 for(float sr : {8000.0f,44100.0f,48000.0f,96000.0f}) {
   auto multiRate=vowel(sr);
   auto detected=a.process(multiRate.data(),int(multiRate.size()),sr,0.95f,16384);
   bool first=false,second=false,third=false;
   for(int i=0;i<detected.formantCount;++i) {
     const float hz=detected.formants[i].frequencyHz;
     first|=std::fabs(hz-700.0f)<250.0f;
     second|=std::fabs(hz-1300.0f)<350.0f;
     third|=std::fabs(hz-2700.0f)<550.0f;
   }
   check(detected.valid&&first&&second&&third,"tracks the same synthetic resonance bands at a supported sample rate");
 }
auto u=a.process(x.data(),int(x.size()),Rate,0.1f,9000);check(!u.valid&&u.formantCount==0,"rejects below voiced-confidence gate");std::vector<float> silence(1024,0);auto q=a.process(silence.data(),int(silence.size()),Rate,1,10000);check(!q.valid,"rejects silence");std::vector<float> bad(512,0.1f);bad[100]=NAN;auto nf=a.process(bad.data(),int(bad.size()),Rate,0.9f,11000);check(!nf.valid,"rejects non-finite samples");auto sh=a.process(x.data(),128,Rate,0.9f,12000);check(!sh.valid,"rejects undersized frames");std::printf("\n%d failure(s)\n",failures);return failures?1:0;}
