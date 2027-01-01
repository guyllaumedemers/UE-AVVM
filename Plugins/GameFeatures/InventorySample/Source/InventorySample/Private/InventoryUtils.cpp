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
#include "InventoryUtils.h"

#include "AVVMCharacter.h"
#include "AVVMGameplaySettings.h"
#include "AVVMGameplayUtils.h"
#include "AVVMGameSession.h"
#include "AVVMSaveGame.h"
#include "AVVMToolkitUtils.h"
#include "DataRegistrySubsystem.h"
#include "InventoryProvider.h"
#include "InventorySettings.h"
#include "ItemObject.h"
#include "StorageHelper.h"
#include "Backend/AVVMOnlineEncodingUtils.h"
#include "Backend/AVVMOnlineInventory.h"
#include "Data/AVVMActorIdentifierTableRow.h"
#include "Data/InventoryProviderTableRow.h"
#include "Dom/JsonObject.h"
#include "Export/InventoryExport.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Tags/InventoryTags.h"

/**
 *	Class description:
 *	
 *	NSJsonInventory is a private namespace for class that should be hidden from project.
 */
namespace NSJsonInventory
{
	struct FJsonInventoryProvider
	{
		int32 Id{INDEX_NONE};
		TMap<FGameplayTag, int32> Loadout{};
		TArray<int32> PrivateItemIds{};
	};

	void ToString(const FJsonInventoryProvider& NewInventoryProvider,
	              FString& OutFormat)
	{
		TSharedPtr<FJsonObject> JsonData = MakeShareable(new FJsonObject);
		JsonData->SetNumberField(TEXT("Id"), NewInventoryProvider.Id);

		TArray<TSharedPtr<FJsonValue>> Loadout{};
		for (const auto& [SlotTag, PrivateItemId] : NewInventoryProvider.Loadout)
		{
			TSharedPtr<FJsonObject> KVPJsonObject = MakeShareable(new FJsonObject);
			KVPJsonObject->SetStringField(TEXT("SlotTag"), SlotTag.ToString());
			KVPJsonObject->SetNumberField(TEXT("PrivateItemId"), PrivateItemId);
			Loadout.Add(MakeShareable(new FJsonValueObject(KVPJsonObject)));
		}

		JsonData->SetArrayField(TEXT("Loadout"), MoveTemp(Loadout));

		TArray<TSharedPtr<FJsonValue>> PrivateItemIds{};
		for (const int32 PrivateItemId : NewInventoryProvider.PrivateItemIds)
		{
			PrivateItemIds.Add(MakeShareable(new FJsonValueNumber(PrivateItemId)));
		}

		JsonData->SetArrayField(TEXT("PrivateItemIds"), MoveTemp(PrivateItemIds));

		FString JsonOutput{};
		auto JsonWriterRef = TJsonWriterFactory<TCHAR>::Create(&JsonOutput);
		if (!FJsonSerializer::Serialize(JsonData.ToSharedRef(), JsonWriterRef))
		{
			return;
		}

		OutFormat = JsonOutput;
	}

	void FromString(const FString& NewPayload,
	                FJsonInventoryProvider& OutInventoryProvider)
	{
		if (NewPayload.IsEmpty())
		{
			return;
		}

		TSharedPtr<FJsonObject> JsonData = MakeShareable(new FJsonObject);

		auto JsonReaderRef = TJsonReaderFactory<TCHAR>::Create(NewPayload);
		if (!FJsonSerializer::Deserialize(JsonReaderRef, JsonData))
		{
			return;
		}

		FJsonInventoryProvider InventoryProvider{};
		InventoryProvider.Id = JsonData->GetIntegerField(TEXT("Id"));
		
		for (const auto& Item : JsonData->GetArrayField(TEXT("Loadout")))
		{
			const TSharedPtr<FJsonObject>* OutKVPJsonObject = nullptr;
			Item->TryGetObject(OutKVPJsonObject);

			if ((OutKVPJsonObject != nullptr) && OutKVPJsonObject->IsValid())
			{
				const FString GameplayTag = (*OutKVPJsonObject)->GetStringField(TEXT("SlotTag"));
				const int32 PrivateItemId = (*OutKVPJsonObject)->GetIntegerField(TEXT("PrivateItemId"));
				InventoryProvider.Loadout.FindOrAdd(FGameplayTag::RequestGameplayTag(FName(GameplayTag)), PrivateItemId);
			}
		}

		for (const auto& PrivateItemId : JsonData->GetArrayField(TEXT("PrivateItemIds")))
		{
			InventoryProvider.PrivateItemIds.Add(PrivateItemId->AsNumber());
		}

		OutInventoryProvider = InventoryProvider;
	}
}

FString UInventoryUtils::CreateDefaultInventoryProviders()
{
	const auto* Subsystem = UDataRegistrySubsystem::Get();
	if (!IsValid(Subsystem))
	{
		return FString{};
	}

	const UDataRegistry* DataRegistry = Subsystem->GetRegistryForType(UInventorySettings::GetFtueInventoryProviderRegistryType());
	if (!IsValid(DataRegistry))
	{
		return FString{};
	}
	
	TArray<const FFtue_InventoryProviderTableRow*> OutRows{};
	DataRegistry->GetAllItems<FFtue_InventoryProviderTableRow>(TEXT(""), OutRows);

	TArray<TSharedPtr<FJsonValue>> OutModifiedPayloads{};
	for (const FFtue_InventoryProviderTableRow* Row : OutRows)
	{
		if (!ensureAlwaysMsgf(Row != nullptr, TEXT("Invalid Row entry.")))
		{
			continue;
		}

		const int32 ProviderId = UAVVMGameplayUtils::GetActorUniqueIdentifierByRegistryId(Row->ParentActorIdentifierId);
		if (!ensureAlwaysMsgf(ProviderId != INDEX_NONE,
		                      TEXT("Missing valid Id for Provider entry.")))
		{
			continue;
		}

		TMap<FGameplayTag, int32> OutLoadout{};
		TArray<int32> OutItems{};

		UInventoryUtils::CreateInventoryProvider(Row, OutLoadout, OutItems);

		FString OutProvider = UInventoryUtils::CreateInventoryProviderJSON(ProviderId, OutLoadout, OutItems);
		OutModifiedPayloads.Add(MakeShareable(new FJsonValueString(MoveTemp(OutProvider))));
	}

	TSharedPtr<FJsonObject> JsonData = MakeShareable(new FJsonObject);
	JsonData->SetArrayField(TEXT("InventoryProviders"), MoveTemp(OutModifiedPayloads));

	FString JsonOutput{};
	auto JsonWriterRef = TJsonWriterFactory<TCHAR>::Create(&JsonOutput);
	if (!FJsonSerializer::Serialize(JsonData.ToSharedRef(), JsonWriterRef))
	{
		return FString{};
	}
	else
	{
		return JsonOutput;
	}
}

void UInventoryUtils::CreateInventoryProvider(const FFtue_InventoryProviderTableRow* TableRowEntry,
                                              TMap<FGameplayTag, int32>& OutLoadout,
                                              TArray<int32>& OutItems)
{
	if (!ensureAlwaysMsgf(TableRowEntry != nullptr, TEXT("Invalid Table Row Entry.")))
	{
		return;
	}

	TMap<int32/*PrivateItemId_WithoutStorage*/, TWeakObjectPtr<const UItemObject>> ItemCDOs{};
	TArray<TWeakObjectPtr<const UItemObject>> OrderedItemCDOs{};
	TArray<int32/*Relationship bitmask*/> ItemsRelationshipBitmask{};
	// @gdemers generate PrivateItemIds for all entries defined for a given Provider
	for (auto& [ItemObjectClass, ProviderItemArray] : TableRowEntry->ParentFtueInventory)
	{
		if (ItemObjectClass.IsNull())
		{
			continue;
		}

		// TODO @gdemers Improve on this. I dont like that its synchronous.
		const UClass* Class = ItemObjectClass.LoadSynchronous();
		if (!IsValid(Class))
		{
			continue;
		}

		const auto* ItemObjectCDO = Class->GetDefaultObject<UItemObject>();
		for (const auto& UniqueItem : ProviderItemArray.Items)
		{
			const int32 PrivateItemId = UInventoryUtils::CreateDefaultPrivateItemId(ItemObjectCDO, UniqueItem);
			if (!ensureAlwaysMsgf(!ItemCDOs.Contains(PrivateItemId), TEXT("Duplicated item definition.")))
			{
				continue;
			}

			ItemCDOs.Add(PrivateItemId, ItemObjectCDO);
			OutItems.Add(PrivateItemId);
			// @gdemers to resolve loadout, we need to only process items tied to character, not other items.
			ItemsRelationshipBitmask.Add(FFtue_ItemObjectProperties::Static_GetRelationshipBitmask(UniqueItem));
			// @gdemers IMPORTANT : collection size mismatch isnt supported, which is why we append duplicated CDO ptr.
			OrderedItemCDOs.Add(ItemObjectCDO);
		}
	}

	// @gdemers all items are initialized. if our inventory provider definition was configured correctly,
	// a valid storage object, or more are available for referencing on relevant items.
	FStorageHelper::HandleStorageAssignment(ItemCDOs, OutItems);

	// @gdemers IMPORTANT We need to append our loadout AFTER our ItemObject PrivateItemId has FULLY
	// initialized. This includes with a valid storage position, otherwise there will be a mismatch during loadout lookup.
	if (!TableRowEntry->bCanInventoryProviderEquipItems || !ensureAlwaysMsgf((OrderedItemCDOs.Num() == OutItems.Num()),
	                                                                         TEXT("Collection size mismatch.")))
	{
		return;
	}

	// @gdemers we may have the same item twice but the item type in question allow equipping in left-hand, or right-hand,
	// so updating our available slot selection is required between assignments.
	TArray<FGameplayTag> AvailableSlotTags{TableRowEntry->DefaultSlotTags};
	for (int32 i = 0; i < OrderedItemCDOs.Num(); ++i)
	{
		const auto& ItemObjectCDO = OrderedItemCDOs[i];
		if (!ItemObjectCDO.IsValid())
		{
			continue;
		}

		// @gdemers items without ties, of attachment tied to items shouldnt be considered for loadout assignment,
		// only elements that have ties to the character. example : armor piece, weapons, necklace, etc...
		if ((RelationshipCharacterBit != (ItemsRelationshipBitmask[i] & RelationshipCharacterBit)))
		{
			continue;
		}

		const auto* SearchResult = AvailableSlotTags.FindByPredicate([AllowedSlots = ItemObjectCDO->BP_GetItemSlotTags()](const FGameplayTag& Tag)
		{
			return AllowedSlots.HasTagExact(Tag);
		});

		const FGameplayTag Tag = (SearchResult != nullptr) ? (*SearchResult) : FGameplayTag::EmptyTag;
		if (!ensureAlwaysMsgf(Tag.IsValid(), TEXT("Failed to find valid tag.")) ||
			!ensureAlwaysMsgf(!OutLoadout.Contains(Tag), TEXT("Duplicated assignment for the current Inventory Provider.")))
		{
			continue;
		}

		AvailableSlotTags.RemoveSingleSwap(Tag);
		// @gdemers OutItems[i] return the proper bitmask with storage referencing, and position included.
		OutLoadout.Add(Tag, OutItems[i]);
	}
}

FString UInventoryUtils::CreateInventoryProviderJSON(const int32 ProviderId,
                                                     const TMap<FGameplayTag, int32>& Loadout,
                                                     const TArray<int32>& PrivateItemIds)
{
	FString OutProvider{};
	NSJsonInventory::ToString(NSJsonInventory::FJsonInventoryProvider{ProviderId, Loadout, PrivateItemIds}, OutProvider);
	return OutProvider;
}

FString UInventoryUtils::ModifyInventoryProvider(const FString& NewPayload,
                                                 const int32 ProviderId,
                                                 const TArray<int32>& NewPrivateIds)
{
	TArray<NSJsonInventory::FJsonInventoryProvider> InventoryProviders{};
	for (const FString& Payload : UInventoryUtils::GetInventoryProviderPayloads(NewPayload))
	{
		NSJsonInventory::FJsonInventoryProvider OutProvider{};
		NSJsonInventory::FromString(Payload, OutProvider);
		InventoryProviders.Add(OutProvider);
	}

	auto* SearchResult = InventoryProviders.FindByPredicate([SearchId = ProviderId](const NSJsonInventory::FJsonInventoryProvider& Provider)
	{
		return (false == (Provider.Id ^ SearchId));
	});

	if (SearchResult != nullptr)
	{
		// @gdemers overwrite all item entries within this provider.
		SearchResult->PrivateItemIds = NewPrivateIds;
	}

	TArray<TSharedPtr<FJsonValue>> OutModifiedPayloads{};
	for (const auto& ModifiedProvider : InventoryProviders)
	{
		FString OutFormat{};
		NSJsonInventory::ToString(ModifiedProvider, OutFormat);
		OutModifiedPayloads.Add(MakeShareable(new FJsonValueString(MoveTemp(OutFormat))));
	}

	TSharedPtr<FJsonObject> JsonData = MakeShareable(new FJsonObject);
	JsonData->SetArrayField(TEXT("InventoryProviders"), MoveTemp(OutModifiedPayloads));

	FString JsonOutput{};
	auto JsonWriterRef = TJsonWriterFactory<TCHAR>::Create(&JsonOutput);
	if (!FJsonSerializer::Serialize(JsonData.ToSharedRef(), JsonWriterRef))
	{
		return FString{};
	}
	else
	{
		return JsonOutput;
	}
}

TArray<FString> UInventoryUtils::GetInventoryProviderPayloads(const FString& NewPayload)
{
	TSharedPtr<FJsonObject> JsonData = MakeShareable(new FJsonObject);

	auto JsonReaderRef = TJsonReaderFactory<TCHAR>::Create(NewPayload);
	if (!FJsonSerializer::Deserialize(JsonReaderRef, JsonData))
	{
		return TArray<FString>{};
	}

	TArray<FString> OutProviders{};
	for (const auto& InventoryProvider : JsonData->GetArrayField(TEXT("InventoryProviders")))
	{
		OutProviders.Add(InventoryProvider->AsString());
	}

	return OutProviders;
}

FString UInventoryUtils::GetInventoryProviderById(const FString& NewPayload,
                                                  const int32 NewProviderId)
{
	const TArray<FString> InventoryProviders = UInventoryUtils::GetInventoryProviderPayloads(NewPayload);
	if (InventoryProviders.IsEmpty())
	{
		return FString{};
	}

	const FString* SearchResult = InventoryProviders.FindByPredicate([SearchId = NewProviderId](const FString& Payload)
	{
		NSJsonInventory::FJsonInventoryProvider OutProvider{};
		NSJsonInventory::FromString(Payload, OutProvider);
		return (false == (OutProvider.Id ^ SearchId));
	});

	if (SearchResult != nullptr)
	{
		return *SearchResult;
	}
	else
	{
		return TEXT("");
	}
}

TArray<FDataRegistryId> UInventoryUtils::TranslatePrivateItemId(const TArray<int32>& NewPrivateItemIds)
{
	const auto GetRegistryId = [](const TArray<FDataRegistryId>& NewRegistryIds,
	                              const TWeakObjectPtr<const UDataRegistrySubsystem>& DataRegistrySubsystem,
	                              const int32 NewPrivateItemId)
	{
		if (!DataRegistrySubsystem.IsValid())
		{
			return FDataRegistryId{};
		}

		const int32 PhysicalGlobalId = UAVVMOnlineInventoryUtils::GetPhysicalGlobalId(NewPrivateItemId);
		for (const auto& RegistryId : NewRegistryIds)
		{
			const auto* Row = DataRegistrySubsystem->GetCachedItem<FAVVMActorIdentifierDataTableRow>(RegistryId);
			if (ensureAlwaysMsgf(Row != nullptr, TEXT("Invalid Row.")) && (Row->UniqueId == PhysicalGlobalId))
			{
				return RegistryId;
			}
		}

		return FDataRegistryId{};
	};

	const auto* Subsystem = UDataRegistrySubsystem::Get();
	if (!IsValid(Subsystem))
	{
		return TArray<FDataRegistryId>{};
	}

	TArray<FDataRegistryId> OutRegistryIds{};
	Subsystem->GetPossibleDataRegistryIdList(UAVVMGameplaySettings::GetActorIdentifierRegistryType(), OutRegistryIds);

	TArray<FDataRegistryId> OutResults{};
	for (const int32 PrivateItemId : NewPrivateItemIds)
	{
		const FDataRegistryId ItemRegistryId = GetRegistryId(OutRegistryIds, Subsystem, PrivateItemId);
		if (!ensureAlwaysMsgf(ItemRegistryId.IsValid(), TEXT("Invalid Registry Id.")))
		{
			continue;
		}

		// @gdemers hard rule : we expect users to define UItemObject DataTable entries with _ItemObject,
		// and ActorIdentifier, ActorDefinition with _ItemActor. This string replace allow conversion from ItemActor
		// to ItemObject using PrivateItemId.
		FString ModifiedString = ItemRegistryId.ItemName.ToString().Replace(TEXT("ItemActor"), TEXT("ItemObject"));
		OutResults.Add(FDataRegistryId
		               {
				               UInventorySettings::GetItemRegistryType(),
				               FName(MoveTemp(ModifiedString))
		               });
	}

	return OutResults;
}

TArray<FDataRegistryId> UInventoryUtils::GetProviderInventoryRegistryIds(const int32 NewProviderId)
{
	// @gdemers lambda to conditionally generate our default provider content
	// for serialization to disk.
	static const auto GenerateDefaultContent = []()
	{
		return UInventoryUtils::CreateDefaultInventoryProviders();
	};
	
	const FStringView FileContent = UAVVMSaveGame::Static_GetSetFileContent(InventoryProviderPayloads, GenerateDefaultContent);
	const FString SearchPayload = UInventoryUtils::GetInventoryProviderById(FileContent.GetData(), NewProviderId);

	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(SearchPayload, OutProvider);
	return TranslatePrivateItemId(OutProvider.PrivateItemIds);
}

TArray<FDataRegistryId> UInventoryUtils::GetBackendProviderInventoryRegistryIds(const UObject* WorldContextObject,
                                                                                const int32 NewProfileId)
{
	const TArray<int32> PrivateItemIds = AAVVMGameSession::Static_GetPlayerInventoryItems(WorldContextObject, NewProfileId);
	return TranslatePrivateItemId(PrivateItemIds);
}

TArray<FDataRegistryId> UInventoryUtils::GetProviderLoadoutRegistryIds(const int32 NewProviderId)
{
	// @gdemers lambda to conditionally generate our default provider content
	// for serialization to disk.
	static const auto GenerateDefaultContent = []()
	{
		return UInventoryUtils::CreateDefaultInventoryProviders();
	};

	const FStringView FileContent = UAVVMSaveGame::Static_GetSetFileContent(InventoryProviderPayloads, GenerateDefaultContent);
	const FString SearchPayload = UInventoryUtils::GetInventoryProviderById(FileContent.GetData(), NewProviderId);

	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(SearchPayload, OutProvider);

	TArray<int32> PrivateItemIds{};
	OutProvider.Loadout.GenerateValueArray(PrivateItemIds);
	return TranslatePrivateItemId(PrivateItemIds);
}

TArray<FDataRegistryId> UInventoryUtils::GetBackendProviderLoadoutRegistryIds(const UObject* WorldContextObject,
                                                                              const int32 NewProfileId)
{
	const TArray<int32> PrivateItemIds = AAVVMGameSession::Static_GetPlayerPresetItems(WorldContextObject, NewProfileId);
	return TranslatePrivateItemId(PrivateItemIds);
}

TArray<int32> UInventoryUtils::GetBackendProviderPlayerFilteredInventoryIds(const UObject* WorldContextObject,
                                                                            const int32 NewProfileId)
{
	// @gdemers load the full inventory list from the owning profile. this will initialize any child item socket
	// to the character, AND their dependent child.
	// We resolve attachment ownership via our bit encoding in during the loading process of the inventory system.
	// See : FAttachmentSocketTargetingHelper::GetDesiredTypedInner.
	return AAVVMGameSession::Static_GetPlayerInventoryItems(WorldContextObject, NewProfileId);
}

TArray<int32> UInventoryUtils::GetBackendProviderDependentActorFilteredInventoryIds(const UObject* WorldContextObject,
                                                                                    const int32 NewProfileId,
                                                                                    const int32 PhysicalGlobalId,
                                                                                    const int32 InstancedId)
{
	// @gdemers parse the dependency graph to retrieve all entries that reference the actor we inspect.
	TArray<int32> InventoryDependencyGraphElements = AAVVMGameSession::Static_GetPlayerInventoryDependencyGraph(WorldContextObject, NewProfileId);
	InventoryDependencyGraphElements.RemoveAll([SearchPhysicalGlobalId = PhysicalGlobalId, SearchInstancedId = InstancedId](const int32 InventoryDependencyGraphElementId)
	{
		const int32 InventoryOwnerPhysicalGlobalId = UAVVMOnlineEncodingUtils::DecodeInt32(InventoryDependencyGraphElementId, GET_ITEM_LOOKUP_VIRTUAL_GLOBAL_ID_BIT_RANGE, GET_ITEM_LOOKUP_VIRTUAL_GLOBAL_ID_RSHIFT);
		const int32 InventoryOwnerInstancedId = UAVVMOnlineEncodingUtils::DecodeInt32(InventoryDependencyGraphElementId, GET_ITEM_LOOKUP_INSTANCED_ID_BIT_RANGE, GET_ITEM_LOOKUP_INSTANCED_ID_RSHIFT);
		return (true == !!(SearchPhysicalGlobalId ^ InventoryOwnerPhysicalGlobalId) && (true == !!(SearchInstancedId ^ InventoryOwnerInstancedId)));
	});

	return InventoryDependencyGraphElements;
}

TArray<int32> UInventoryUtils::FilterSet(const TArray<int32>& PrivateItemIds,
                                         const TArray<int32>& InventoryDependencyGraphElementIds)
{
	TSet<FString/*PhysicalGlobalId_InstancedId*/> QuickAccess{};
	QuickAccess.Reserve(InventoryDependencyGraphElementIds.Num());
	
	for (const int32 InventoryDependencyGraphElementId : InventoryDependencyGraphElementIds)
	{
		const int32 PhysicalGlobalId = UAVVMOnlineEncodingUtils::DecodeInt32(InventoryDependencyGraphElementId, GET_ITEM_LOOKUP_VIRTUAL_GLOBAL_ID_BIT_RANGE, GET_ITEM_LOOKUP_VIRTUAL_GLOBAL_ID_RSHIFT);
		const int32 InstancedId = UAVVMOnlineEncodingUtils::DecodeInt32(InventoryDependencyGraphElementId, GET_ITEM_LOOKUP_INSTANCED_ID_BIT_RANGE, GET_ITEM_LOOKUP_INSTANCED_ID_RSHIFT);
		QuickAccess.Add(FString::Printf(TEXT("%d_%d"), PhysicalGlobalId, InstancedId));
	}

	TArray<int32> OutResults{PrivateItemIds};
	OutResults.RemoveAll([&](const int32 PrivateItemId)
	{
		const int32 PhysicalGlobalId = UAVVMOnlineEncodingUtils::DecodeInt32(PrivateItemId, GET_ELEMENT_VIRTUAL_GLOBAL_ID_BIT_RANGE, GET_ELEMENT_VIRTUAL_GLOBAL_ID_RSHIFT);
		const int32 InstancedId = UAVVMOnlineEncodingUtils::DecodeInt32(PrivateItemId, GET_ELEMENT_INSTANCED_ID_BIT_RANGE, GET_ELEMENT_INSTANCED_ID_RSHIFT);
		return (false == QuickAccess.Contains(FString::Printf(TEXT("%d_%d"), PhysicalGlobalId, InstancedId)));
	});

	return OutResults;
}

void UInventoryUtils::GetInventoryProvider(const FString& NewPayload,
                                           int32& OutProviderId,
                                           TMap<FGameplayTag, int32>& OutLoadout,
                                           TArray<int32>& OutPrivateItemIds)
{
	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(NewPayload, OutProvider);

	OutProviderId = OutProvider.Id;
	OutLoadout = OutProvider.Loadout;
	OutPrivateItemIds = OutProvider.PrivateItemIds;
}

int32 UInventoryUtils::CreateDefaultPrivateItemId(const UItemObject* ItemObjectCDO,
                                                  const FFtue_ItemObjectProperties& ProviderItemProperties)
{
	if (!IsValid(ItemObjectCDO))
	{
		return INDEX_NONE;
	}

	// @gdemers Relationship bitmask define dependency on another element (example :
	// an attachment being dependent on a character, or weapon). 
	const int32 RelationshipBitMask = FFtue_ItemObjectProperties::Static_GetRelationshipBitmask(ProviderItemProperties);
	const int32 PhysicalGlobalId = UInventoryUtils::GetObjectUniqueIdentifier(ItemObjectCDO);
	const int32 VirtualGlobalId = UAVVMOnlineInventoryUtils::TranslatePhysicalAddressing(RelationshipBitMask, PhysicalGlobalId);

	const int32 InstancedId = UAVVMOnlineEncodingUtils::EncodeInt32(ProviderItemProperties.InstancedId, GET_ELEMENT_INSTANCED_ID_BIT_RANGE, GET_ELEMENT_INSTANCED_ID_RSHIFT);

	int32 VirtualStorageId = 0;
	if (false == !!RelationshipBitMask/*storage, or 000 bitmask*/)
	{
		const int32 BaseId = (PhysicalGlobalId - GET_STORAGE_PHYSICAL_ADDRESSING_OFFSET);
		// @gdemers IMPORTANT : Remember that Storage are valid UItemObject references (ex: a backpack, belt-pouch, etc...)
		// Our Storage Virtual Global Id encoded within the PrivateItemId will simply be duplicated into the range defined for storage.
		VirtualStorageId = UAVVMOnlineEncodingUtils::EncodeInt32(BaseId, GET_STORAGE_VIRTUAL_GLOBAL_ID_BIT_RANGE, GET_STORAGE_VIRTUAL_GLOBAL_ID_RSHIFT);
	}

	const int32 StackCount = UAVVMOnlineEncodingUtils::EncodeInt32(ProviderItemProperties.StackCount, GET_ELEMENT_STACK_COUNT_BIT_RANGE, GET_ELEMENT_STACK_COUNT_RSHIFT);
	// @gdemers StoragePosition is managed by the calling function, and require all PrivateItemId to be
	// created first. Doing so, a storage Item will have been created, based on system requirements, and used during the binding process
	// to set storage positions for each objects defined in the inventory system of this provider actor.
	return (RelationshipBitMask
		+ VirtualGlobalId
		+ InstancedId
		+ VirtualStorageId
		+ StackCount);
}

int32 UInventoryUtils::GetItemPrivateId(const FString& NewPayload,
                                        const TArray<int32>& NewPrivateIds,
                                        const int32 PhysicalGlobalId)
{
	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(NewPayload, OutProvider);

	TArray<int32> FilteredSet = OutProvider.PrivateItemIds;
	for (const int32 PrivateId : NewPrivateIds)
	{
		FilteredSet.Remove(PrivateId);
	}

	const int32* SearchResult = FilteredSet.FindByPredicate([SearchId = PhysicalGlobalId](const int32 NewPrivateItemId)
	{
		// @gdemers filter the PrivateItemId that represent our complex encoding, and translate the virtual id parsed
		// from the integer into a physical id for comparison.
		const int32 OutPhysicalGlobalId = UAVVMOnlineInventoryUtils::GetPhysicalGlobalId(NewPrivateItemId);
		return (false == (OutPhysicalGlobalId ^ SearchId))/*if both bits are identical, return 0.*/;
	});

	if (SearchResult != nullptr)
	{
		return *SearchResult;
	}
	else
	{
		return INDEX_NONE;
	}
}

int32 UInventoryUtils::GetItemPrivateIdUsingStoragePosition(const FString& NewPayload,
                                                            const TArray<int32>& NewPrivateIds,
                                                            const int32 ItemStoragePosition)
{
	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(NewPayload, OutProvider);

	TArray<int32> FilteredSet = OutProvider.PrivateItemIds;
	for (const int32 PrivateId : NewPrivateIds)
	{
		FilteredSet.Remove(PrivateId);
	}

	const int32* SearchResult = FilteredSet.FindByPredicate([SearchStorage = ItemStoragePosition](const int32 Value)
	{
		const int32 OutValue = UAVVMOnlineEncodingUtils::FilterInt32(Value, GET_STORAGE_POSITION_BIT_RANGE, GET_STORAGE_POSITION_RSHIFT);
		return (false == (OutValue ^ SearchStorage))/*if both bits are identical, return 0.*/;
	});

	if (SearchResult != nullptr)
	{
		return *SearchResult;
	}
	else
	{
		return INDEX_NONE;
	}
}

int32 UInventoryUtils::GetObjectUniqueIdentifier(const UItemObject* Item)
{
	if (!IsValid(Item))
	{
		return INDEX_NONE;
	}
	else
	{
		const FDataRegistryId RegistryId = {UAVVMGameplaySettings::GetActorIdentifierRegistryType(), Item->BP_GetItemActorId().ItemName};
		return UAVVMGameplayUtils::GetActorUniqueIdentifierByRegistryId(RegistryId);
	}
}

bool UInventoryUtils::GetOuterSourceType(const AActor* Outer, EItemSrcType& OutSrcType)
{
	if (!ensureAlwaysMsgf(IsValid(Outer), TEXT("Invalid Outer!")) ||
		!UAVVMToolkitUtils::IsBlueprintScriptInterfaceValid<const UInventoryProvider>(Outer))
	{
		return false;
	}

	OutSrcType = IInventoryProvider::Execute_GetItemSrcType(Outer);
	const bool bIsNone = EnumHasAnyFlags(OutSrcType, EItemSrcType::None);
	if (!ensureAlwaysMsgf(!bIsNone, TEXT("IInventoryProvider::GetItemSrcType is None. Check if it was properly overriden.")))
	{
		return false;
	}

	return true;
}

FGameplayTag UInventoryUtils::GetItemSlotTag(const UObject* Outer,
                                             const int32 ProviderId,
                                             const int32 PrivateItemId)
{
	if (!IsValid(Outer))
	{
		return FGameplayTag::EmptyTag;
	}

	auto OutResult = FGameplayTag::EmptyTag;

	const auto* Character = Cast<AAVVMCharacter>(Outer);
	if (IsValid(Character) && Character->IsPlayerControlled())
	{
		OutResult = AAVVMGameSession::Static_GetPlayerPresetSlot(Outer, ProviderId/*calling Player UniqueId*/, PrivateItemId);
	}
	else
	{
		// @gdemers we may attempt retrieving the inventory for an NPC actor
		// (or any other actor type) that are defined in backend.
		OutResult = AAVVMGameSession::Static_GetActorPresetSlot(Outer, ProviderId/*calling Actor UniqueId*/, PrivateItemId);
	}

	return OutResult;
}

FGameplayTag UInventoryUtils::GetItemSlotTagFromPayload(const FString& NewPayload,
                                                        const int32 PrivateItemId)
{
	NSJsonInventory::FJsonInventoryProvider OutProvider{};
	NSJsonInventory::FromString(NewPayload, OutProvider);

	const auto* SearchResult = OutProvider.Loadout.FindKey(PrivateItemId);
	if (SearchResult != nullptr)
	{
		return *SearchResult;
	}
	else
	{
		return FGameplayTag::EmptyTag;
	}
}

TArray<int32> UInventoryUtils::GetRuntimeUniqueIds(const TArray<UItemObject*>& Items)
{
	TArray<int32> OutResults{};
	for (const UItemObject* Item : Items)
	{
		// @gdemers return the runtime version of our UItemObject::PrivateItemId
		// so we can compare against the version serialized with our backend.
		const int32 ItemId = UItemObjectUtils::MakeRuntimePrivateItemId(Item);
		if (ensureAlwaysMsgf(ItemId != INDEX_NONE, TEXT("Couldn't generate a valid PrivateItemId using runtime information.")))
		{
			OutResults.AddUnique(ItemId);
		}
	}

	return OutResults;
}
