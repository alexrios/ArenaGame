// ArenaFramework
#include "Audio/ArenaAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "UObject/StrongObjectPtr.h"

void ArenaAudio::PlayWorld(const UObject* Context, USoundBase* Sound, const FVector& Location, EArenaSoundRange Range, float Volume)
{
 if (!Sound || !Context) return;
 check(IsInGameThread());
 static TStrongObjectPtr<USoundAttenuation> Profiles[3];
 static TStrongObjectPtr<USoundConcurrency> VoiceLimit;
 const int32 Index=int32(Range);
 if (!Profiles[Index].IsValid())
 {
  Profiles[Index].Reset(NewObject<USoundAttenuation>(GetTransientPackage()));
  auto& Settings=Profiles[Index]->Attenuation;
  Settings.bAttenuate=true; Settings.bSpatialize=true;
  Settings.DistanceAlgorithm=EAttenuationDistanceModel::Logarithmic;
  Settings.AttenuationShapeExtents=FVector(Index==2 ? 180.f : 60.f,0,0);
  Settings.FalloffDistance=Index==0 ? 2800.f : Index==1 ? 4500.f : 9500.f;
  Settings.NonSpatializedRadiusStart=0; Settings.NonSpatializedRadiusEnd=40;
  // Continuous traces on every rapid-fire voice would compete with gameplay collision.
  Settings.bEnableOcclusion=false;
 }
 if (!VoiceLimit.IsValid())
 {
  VoiceLimit.Reset(NewObject<USoundConcurrency>(GetTransientPackage()));
  VoiceLimit->Concurrency.MaxCount=32;
  VoiceLimit->Concurrency.ResolutionRule=EMaxConcurrentResolutionRule::StopQuietest;
 }
 UGameplayStatics::PlaySoundAtLocation(Context,Sound,Location,FRotator::ZeroRotator,Volume,1.f,0.f,
  Profiles[Index].Get(),VoiceLimit.Get());
}
