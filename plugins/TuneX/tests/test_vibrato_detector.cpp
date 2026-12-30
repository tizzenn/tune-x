#include "../src/dsp/VibratoDetector.h"
#include <cmath>
#include <cstdio>
#include <limits>
int main() {
 int failures=0;
 const auto check=[&failures](bool ok,const char* label) {
  std::printf("%s %s\n",ok?"PASS":"FAIL",label);
  if(!ok) ++failures;
 };
 tunex::VibratoDetector detector;
 tunex::VibratoDetector::Result result;
 for(int i=0;i<260;++i) {
  const float cents=18.0f*std::sin(2.0f*3.14159265358979323846f*5.0f*static_cast<float>(i)*0.005f);
  result=detector.process(cents,5.0f);
 }
 check(result.confidence>0.55f&&result.frequencyHz>=4.0f&&result.frequencyHz<=6.0f&&result.amplitudeCents>10.0f,"detects sustained 5 Hz, 18-cent vibrato");
 detector.reset();
 for(int i=0;i<320;++i) {
  const float time=static_cast<float>(i)*0.005f;
  const float cents=18.0f*std::sin(2.0f*3.14159265358979323846f*5.0f*time)+
                    4.0f*std::sin(2.0f*3.14159265358979323846f*15.0f*time);
  result=detector.process(cents,5.0f);
 }
 check(result.confidence>0.55f&&result.frequencyHz>=4.0f&&result.frequencyHz<=6.0f,
       "finds in-band vibrato despite a faster superimposed modulation");
 detector.reset();
 for(int i=0;i<220;++i) {
  const float cents=12.0f*std::sin(2.0f*3.14159265358979323846f*3.5f*static_cast<float>(i)*0.010f);
  result=detector.process(cents,10.0f);
 }
 check(result.confidence>0.55f&&result.frequencyHz>=3.0f&&result.frequencyHz<=4.0f,"detects lower-rate vibrato with a 10 ms analysis frame");
 detector.reset();
 for(int i=0;i<80;++i) {
  const float cents=14.0f*std::sin(2.0f*3.14159265358979323846f*3.125f*static_cast<float>(i)*0.064f);
  result=detector.process(cents,64.0f);
 }
 check(result.confidence>0.55f&&result.frequencyHz>=3.0f&&result.frequencyHz<=3.5f,
       "detects low-rate vibrato with a 64 ms frame at the 8 kHz host limit");
 detector.reset();
 for(int i=0;i<260;++i) {
  const float cents=16.0f*std::sin(2.0f*3.14159265358979323846f*10.0f*static_cast<float>(i)*0.005f);
  result=detector.process(cents,5.0f);
 }
 check(result.confidence<0.35f,"rejects 10 Hz modulation rather than its 5 Hz subharmonic");
 detector.reset();
 for(int i=0;i<220;++i) {
  const float cents=16.0f*std::sin(2.0f*3.14159265358979323846f*10.0f*static_cast<float>(i)*0.010f);
  result=detector.process(cents,10.0f);
 }
 check(result.confidence<0.35f,"rejects 10 Hz subharmonic alias with a 10 ms analysis frame");
 detector.reset();
 for(int i=0;i<320;++i) {
  const float cents=16.0f*std::sin(2.0f*3.14159265358979323846f*2.0f*static_cast<float>(i)*0.005f);
  result=detector.process(cents,5.0f);
 }
 check(result.confidence<0.35f,"rejects 2 Hz modulation below the vibrato band");
 detector.reset();
 for(int i=0;i<260;++i) result=detector.process(0.12f*static_cast<float>(i),5.0f);
 check(result.confidence<0.35f,"does not classify a slow pitch glide as vibrato");
 detector.reset();
 for(int i=0;i<260;++i) {
  const float cents=18.0f*std::sin(2.0f*3.14159265358979323846f*5.0f*static_cast<float>(i)*0.005f);
  result=detector.process(cents,5.0f);
 }
 for(int i=0;i<30;++i) result=detector.process(0.0f,5.0f);
 check(result.confidence<0.35f,
       "releases stale vibrato detection after the periodic movement stops");
 detector.reset();
 unsigned int randomState=0x13579BDFu;
 for(int i=0;i<260;++i) {
  randomState=randomState*1664525u+1013904223u;
  const float noise=static_cast<float>((randomState>>8)&0x00FFFFFFu)/8388607.5f-1.0f;
  result=detector.process(noise*5.0f,5.0f);
 }
 check(result.confidence<0.65f,"does not confidently classify deterministic aperiodic modulation");
 const auto invalid=detector.process(10.0f,std::numeric_limits<float>::quiet_NaN());
 check(invalid.confidence==0.0f,"invalid frame duration resets detector safely");
 std::printf("\n%d failure(s)\n",failures);
 return failures==0?0:1;
}
