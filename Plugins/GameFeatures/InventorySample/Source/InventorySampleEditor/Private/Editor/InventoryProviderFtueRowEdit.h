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

#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "InventoryProviderFtueRowEdit.generated.h"

class IDetailsView;
class UItemDefinitionDataAsset;

/**
 *	Class description:
 *	
 *	UInventoryProvider_ItemPropertyEditorObject is a wrapper type for exposing Object details for an item to the editor. Using UObject derive type,
 *	we can use the FPropertyEditor, and the underline SExpandableArea + FDetailArrayBuilder to handle collection change actions such as Add/Remove.
 */
UCLASS(NotBlueprintable)
class INVENTORYSAMPLEEDITOR_API UInventoryProvider_ItemPropertyEditorObject : public UObject
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(Categories="PrivateItemId.Relationship", ToolTip="Singular tag relationship for item in storage, and Two tag relationship on composed items (attachment tied to item/character). Note : Storage is a special case, and should leave this field empty."))
	FGameplayTagContainer ItemRelationshipTags{FGameplayTagContainer::EmptyContainer};
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	TSoftObjectPtr<UItemDefinitionDataAsset> ItemDefinition{nullptr};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers")
	bool bHasAttachments{false};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(Categories="InventorySample.Attachment.Slot", EditCondition="bHasAttachments", EditConditionHides))
	TMap<FGameplayTag/*Attachment Slot Tag*/, TSoftObjectPtr<UItemDefinitionDataAsset>> AttachmentDefinitions{};

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Designers", meta=(ClampMin="1", ClampMax="63", EditCondition="!bHasAttachments", EditConditionHides))
	int32 StackSize{INDEX_NONE};
};

/**
 *	Class description:
 *	
 *	SInventoryProviderFtueRowEdit is a Slate Widget appending ListView used for defining an Item composition.
 */
class INVENTORYSAMPLEEDITOR_API SInventoryProviderFtueRowEdit : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInventoryProviderFtueRowEdit){}
	SLATE_END_ARGS()

	/** Constructs this widget with InArgs */
	void Construct(const FArguments& InArgs);
	
	const UInventoryProvider_ItemPropertyEditorObject* GetData() const;
	FString GetNamePretty() const;

private:
	TStrongObjectPtr<UInventoryProvider_ItemPropertyEditorObject> DependentAttachmentProperties{nullptr};
};
