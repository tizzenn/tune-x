#include "FormantEnvelopeAnalyzer.h"
#include <algorithm>
#include <cmath>
namespace tunex {
namespace { constexpr float Pi=3.14159265358979323846f, MinRms=1.0e-4f; }
FormantEnvelopeAnalyzer::Result FormantEnvelopeAnalyzer::process(const float* samples,int n,float rate,float voiced,std::uint64_t center) const noexcept {
 Result out; out.centerSample=center;
 if(!samples||n<256||n>MaxFrameSize||!std::isfinite(rate)||rate<8000||rate>96000||!std::isfinite(voiced)||voiced<0||voiced>1||voiced<0.35f) return out;
 const int requestedOrder=static_cast<int>(std::ceil(16.0f*rate/16000.0f));
 const int orderCount=std::max(16,std::min(LpcOrder,((requestedOrder+7)/8)*8));
 const float preEmphasis=std::pow(0.97f,16000.0f/rate);
 float frame[MaxFrameSize]{},r[LpcOrder+1]{},a[LpcOrder+1]{},prev[LpcOrder+1]{};
 double energy=0; float prior=0.0f;
 for(int i=0;i<n;++i){float x=samples[i];if(!std::isfinite(x))return out;float emph=x-preEmphasis*prior;prior=x;float w=0.54f-0.46f*std::cos(2*Pi*i/(n-1));frame[i]=emph*w;energy+=double(x)*x;}
 out.rms=std::sqrt(energy/n);if(!std::isfinite(out.rms)||out.rms<MinRms)return out;
 for(int lag=0;lag<=orderCount;++lag){double sum=0;for(int i=lag;i<n;++i)sum+=double(frame[i])*frame[i-lag];r[lag]=float(sum);}
 if(!std::isfinite(r[0])||r[0]<=1e-12f)return out;
 float error=r[0];
 for(int order=1;order<=orderCount;++order){double residual=r[order];for(int j=1;j<order;++j)residual+=double(a[j])*r[order-j];float k=float(-residual/error);if(!std::isfinite(k)||std::fabs(k)>=0.995f)return out;for(int j=1;j<order;++j)prev[j]=a[j];a[order]=k;for(int j=1;j<order;++j)a[j]=prev[j]+k*prev[order-j];error*=1-k*k;if(!std::isfinite(error)||error<=1e-12f)return out;}
 const float analysisMaximumHz=std::min(rate*0.5f,4500.0f);
 const float binHz=analysisMaximumHz/(SpectrumBins-1);
 for(int bin=0;bin<SpectrumBins;++bin){float hz=binHz*bin,omega=2*Pi*hz/rate;double re=1,im=0;for(int k=1;k<=orderCount;++k){re+=double(a[k])*std::cos(omega*k);im-=double(a[k])*std::sin(omega*k);}out.envelopeDb[bin]=float(-10*std::log10(std::max(re*re+im*im,1e-12)));}
 const int prominenceRadius=std::max(2,std::min(SpectrumBins/8,static_cast<int>(std::lround(120.0f/binHz))));
 for(int bin=prominenceRadius;bin<SpectrumBins-prominenceRadius;++bin){float hz=binHz*bin;if(hz<180||hz>analysisMaximumHz)continue;float prominence=out.envelopeDb[bin]-0.5f*(out.envelopeDb[bin-prominenceRadius]+out.envelopeDb[bin+prominenceRadius]);if(prominence<0.5f||out.envelopeDb[bin]<out.envelopeDb[bin-1]||out.envelopeDb[bin]<=out.envelopeDb[bin+1])continue;
 const float curvature=out.envelopeDb[bin-1]-2.0f*out.envelopeDb[bin]+out.envelopeDb[bin+1];if(curvature>=-1.0e-5f)continue;const float halfWidthBins=std::sqrt(std::max(1.0f,prominence/std::max(1.0e-5f,-curvature)));const float bandwidth=2.0f*halfWidthBins*binHz;if(bandwidth<40||bandwidth>1200)continue;
 float refined=float(bin),y0=out.envelopeDb[bin-1],y1=out.envelopeDb[bin],y2=out.envelopeDb[bin+1],den=y0-2*y1+y2;if(std::fabs(den)>1e-6f)refined+=0.5f*(y0-y2)/den;
 float confidence=std::max(0.0f,std::min(1.0f,(prominence-0.5f)/6))*voiced;
 if(out.formantCount<MaxFormants)out.formants[out.formantCount++]={refined*binHz,bandwidth,prominence,confidence};
 else {int weakest=0;for(int i=1;i<MaxFormants;++i)if(out.formants[i].prominenceDb<out.formants[weakest].prominenceDb)weakest=i;if(prominence>out.formants[weakest].prominenceDb)out.formants[weakest]={refined*binHz,bandwidth,prominence,confidence};}}
 for(int i=0;i<out.formantCount;++i)for(int j=i+1;j<out.formantCount;++j)if(out.formants[j].frequencyHz<out.formants[i].frequencyHz)std::swap(out.formants[i],out.formants[j]);
 out.confidence=out.formantCount?std::min(1.0f,voiced*out.formantCount/3.0f):0;out.valid=out.formantCount>0;return out;
}
}
