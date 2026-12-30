#include "VibratoDetector.h"
#include <algorithm>
#include <cmath>
namespace tunex {
namespace
{
double normalizedCorrelation(const float* history,
                             int writeIndex,
                             int count,
                             int lag,
                             double mean)
{
    double cross = 0.0;
    double leftEnergy = 0.0;
    double rightEnergy = 0.0;
    const int pairs = count - lag;
    for (int i = 0; i < pairs; ++i)
    {
        const int leftIndex = (writeIndex - count + i + 192) % 192;
        const int rightIndex = (leftIndex + lag) % 192;
        const double left = history[leftIndex] - mean;
        const double right = history[rightIndex] - mean;
        cross += left * right;
        leftEnergy += left * left;
        rightEnergy += right * right;
    }
    const double denominator = std::sqrt(leftEnergy * rightEnergy);
    return denominator > 1.0e-12 ? cross / denominator : -1.0;
}
}
void VibratoDetector::reset() {
 for(float& sample:history_) sample=0.0f;
 writeIndex_=0; count_=0; baselineCents_=0.0f; quietDurationMs_=0.0f; baselineReady_=false;
}
VibratoDetector::Result VibratoDetector::process(float residualCents,float frameDurationMs) {
 Result result;
 if(!std::isfinite(residualCents)||!std::isfinite(frameDurationMs)||
    frameDurationMs<1.0f||frameDurationMs>100.0f||std::fabs(residualCents)>2400.0f) {
  reset(); return result;
 }
 if(!baselineReady_) { baselineCents_=residualCents; baselineReady_=true; }
 else {
  const float alpha=1.0f-std::exp(-frameDurationMs/180.0f);
  baselineCents_+=alpha*(residualCents-baselineCents_);
 }
 const float residual=residualCents-baselineCents_;
 // Discard stale periodic history after a sustained near-zero residual.
 // A vibrato crosses its centre briefly, but cannot remain this quiet for
 // 100 ms; this avoids preserving a stopped vibrato for the full ring span.
 if(std::fabs(residual)<1.25f) {
  quietDurationMs_+=frameDurationMs;
  if(quietDurationMs_>=100.0f) {
   for(float& sample:history_) sample=0.0f;
   writeIndex_=0;
   count_=0;
   quietDurationMs_=0.0f;
   return result;
  }
 } else {
  quietDurationMs_=0.0f;
 }
 history_[writeIndex_]=residual;
 writeIndex_=(writeIndex_+1)%HistorySize;
 count_=std::min(count_+1,HistorySize);
 if(static_cast<float>(count_)*frameDurationMs<2.0f*1000.0f/3.0f) return result;
 double mean=0.0;
 for(int i=0;i<count_;++i) {
  const int index=(writeIndex_-count_+i+HistorySize)%HistorySize;
  mean+=history_[index];
 }
 mean/=static_cast<double>(count_);
 double energy=0.0;
 for(int i=0;i<count_;++i) {
  const int index=(writeIndex_-count_+i+HistorySize)%HistorySize;
  const double value=history_[index]-mean; energy+=value*value;
 }
 const double rms=std::sqrt(energy/static_cast<double>(count_));
 result.amplitudeCents=static_cast<float>(rms*1.41421356237);
 if(result.amplitudeCents<2.5f) return result;
 const int minLag=std::max(2,static_cast<int>(std::ceil(1000.0f/(9.0f*frameDurationMs))));
 const int maxLag=std::min(count_/2,static_cast<int>(std::floor(1000.0f/(3.0f*frameDurationMs))));
 double correlations[98]{};
 // Candidate lags are bounded by the 3–9 Hz search band. Compute only
 // that interval plus its neighbours; the half-period alias is evaluated
 // separately for the winning candidate below.
 for(int lag=std::max(1,minLag-1);lag<=maxLag+1;++lag)
  correlations[lag]=normalizedCorrelation(
      history_,writeIndex_,count_,lag,mean);
 double bestCorrelation=-1.0;
 int bestLag=0;
 // Find the first strong autocorrelation peak, not the strongest peak.
 // Later peaks can be integer-period aliases (e.g. 10 Hz mistaken for 5 Hz).
 const int firstCandidateLag=std::max(2,minLag);
 for(int lag=firstCandidateLag;lag<=maxLag;++lag) {
  const double correlation=correlations[lag];
  if(correlation>0.55 &&
     correlation>=correlations[lag-1] &&
     correlation>=correlations[lag+1]) {
   bestCorrelation=correlation;
   bestLag=lag;
   break;
  }
 }
 if(bestLag<minLag)
  bestLag=0;
 // A strong half-lag peak means the apparent period may be a subharmonic
 // (for example, 10 Hz reported as 5 Hz). Do not reject a genuine slower
 // vibrato merely because it contains a faster secondary modulation.
 if(bestLag>=4) {
  const double halfLagCorrelation=normalizedCorrelation(
      history_,writeIndex_,count_,bestLag/2,mean);
  if(halfLagCorrelation>0.85 &&
     halfLagCorrelation>bestCorrelation-0.05)
   bestLag=0;
 }
 if(bestLag>0) {
  result.frequencyHz=1000.0f/(static_cast<float>(bestLag)*frameDurationMs);
  result.confidence=static_cast<float>(std::max(0.0,std::min(1.0,(bestCorrelation-0.35)/0.45)));
 }
 return result;
}
}
