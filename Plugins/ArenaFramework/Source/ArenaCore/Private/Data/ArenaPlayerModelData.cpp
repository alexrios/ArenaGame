// ArenaFramework

#include "Data/ArenaPlayerModelData.h"

const FArenaMD3AnimDef& UArenaPlayerModelData::GetAnimDef(EArenaMD3Anim Anim) const
{
	if (const FArenaMD3AnimDef* Found = Anims.Find(Anim))
	{
		return *Found;
	}
	static const FArenaMD3AnimDef Default;
	return Default;
}

const FArenaMD3SkinVariant* UArenaPlayerModelData::FindSkinVariant(FName Variant) const
{
	return Skins.FindByPredicate([Variant](const FArenaMD3SkinVariant& Skin)
	{
		return Skin.Variant == Variant;
	});
}

UArenaPlayerModelData* UArenaPlayerModelData::LoadForModel(FName ModelKey)
{
	if (ModelKey.IsNone())
	{
		return nullptr;
	}
	FString Lower = ModelKey.ToString().ToLower();
	if (Lower.IsEmpty())
	{
		return nullptr;
	}
	Lower[0] = FChar::ToUpper(Lower[0]);
	const FString Path = FString::Printf(TEXT("/Game/Arena/OA/Players/%s/PMD_%s.PMD_%s"), *Lower, *Lower, *Lower);
	return Cast<UArenaPlayerModelData>(FSoftObjectPath(Path).TryLoad());
}
