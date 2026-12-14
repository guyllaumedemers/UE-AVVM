//Copyright(c) 2025 gdemers
//
//Permission is hereby granted, free of charge, to any person obtaining a copy
//of this software and associated documentation files(the "Software"), to deal
//in the Software without restriction, including without limitation the rights
//to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
//copies of the Software, and to permit persons to whom the Software is
//furnished to do so, subject to the following conditions :
//
//The above copyright notice and this permission notice shall be included in all
//copies or substantial portions of the Software.
//
//THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
//AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
//SOFTWARE.
#pragma once

#include "CoreMinimal.h"

#include "DataRegistryId.h"
#include "GameplayTagContainer.h"
#include "Data/AVVMDataTableRow.h"
#include "Engine/DataTable.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "InventoryProviderTableRow.generated.h"

class UItemObject;

/**
 *	Class description:
 *	
 *	FFtue_ItemObjectProperties are user defined values that participate in the generation of a
 *	PrivateItemId for providers such as NPC, shops, etc...
 */
USTRUCT(BlueprintType)
struct INVENTORYSAMPLE_API FFtue_ItemObjectProperties
{
	GENERATED_BODY()

	static const int32 Static_GetRelationshipBitmask(const FFtue_ItemObjectProperties& ItemProperties);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(Categories="PrivateItemId.Relationship", ToolTip="Singular tag relationship for item in storage, and Two tag relationship on composed items (attachment tied to item/character). Note : Storage is a special case, and should leave this field empty."))
	FGameplayTagContainer RelationshipTags{FGameplayTagContainer::EmptyContainer};

	// @gdemers see AVVMOnlineInventory.h
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ClampMin="1", ClampMax="63"))
	int32 InstancedId{INDEX_NONE};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ClampMin="1", ClampMax="127"))
	int32 StackCount{INDEX_NONE};
};

/**
 *	Class description:
 *	
 *	FFtue_ItemObjectArray is a context struct that aggregate item definition of identical type.
 */
USTRUCT(BlueprintType)
struct INVENTORYSAMPLE_API FFtue_ItemObjectArray
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ShowOnlyInnerProperties, ToolTip="Define how many instances of this item exist in the user inventory."))
	TArray<FFtue_ItemObjectProperties> Items{};
};

/**
 *	Class description:
 *	
 *	FFtue_InventoryProviderTableRow is a Row type that define the Ftue values used to initialize an
 *	Inventory Provider when first launching the game, and serializing to disk.
 *	
 *	Notes : Item defined in this Row Table are unique elements. Complex scheme, such as a weapon with attachments
 *	are pre-baked from the Item Actor definition a UItemObject reference. There shouldn't be any relationship between items here!
 */
USTRUCT(BlueprintType)
struct INVENTORYSAMPLE_API FFtue_InventoryProviderTableRow : public FAVVMDataTableRow
{
	GENERATED_BODY()

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	virtual TArray<FSoftObjectPath> GetResourcesPaths() const override;

	// @gdemers the unique identifier that represent the inventory provider actor. example : a shop.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ItemStruct="AVVMActorIdentifierDataTableRow"))
	FDataRegistryId ParentActorIdentifierId{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bCanInventoryProviderEquipItems{false};

	// @gdemers slot tags used to bind an item to an abstract location within the loadout system.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(Categories="InventorySample.Loadout.Slot", EditCondition="bCanInventoryProviderEquipItems", EditConditionHides))
	TArray<FGameplayTag> DefaultSlotTags{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	TMap<TSoftClassPtr<UItemObject>, FFtue_ItemObjectArray> ParentFtueInventory{};
};
