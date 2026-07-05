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
