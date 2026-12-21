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
#include "InventoryProviderFtueWindow.h"

#include "InventoryProviderFtueRowEdit.h"
#include "Backend/AVVMOnlineEncodingUtils.h"
#include "Backend/AVVMOnlineInventory.h"
#include "Data/ItemDefinitionDataAsset.h"
#include "Misc/MessageDialog.h"
#include "SWidgets/AVVMEditorToolkitPluginLegend.h"
#include "Tags/InventoryTags.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SWidgetSwitcher.h"

void SInventoryProviderFtueWindow::Construct(const FArguments& InArgs)
{
	SAssignNew(ScrollBar, SScrollBar)
	.AlwaysShowScrollbar(true)
	.Orientation(EOrientation::Orient_Vertical);

	// Name List
	SAssignNew(ListViewWidget, SListView<FName>)
	.ListItemsSource(&SourceEntries)
	.ExternalScrollbar(ScrollBar)
	.ConsumeMouseWheel(EConsumeMouseWheel::WhenScrollingPossible)
	.SelectionMode(ESelectionMode::Multi)
	.ListViewStyle(&FAppStyle::Get().GetWidgetStyle<FTableViewStyle>("SimpleListView"))
	.OnGenerateRow(this, &SInventoryProviderFtueWindow::OnGenerateRow);

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.Padding(12.f)
		[
			SNew(SAVVMEditorToolkitPluginLegend)
			.Visibility(this, &SInventoryProviderFtueWindow::OnVisibilityChanged_ModeLegend)
			.HeaderTitle(NSLOCTEXT("AVVMEditorToolkit", "UFtueInventoryProviderDataEditObject::Legend", "Property Legend"))
			.Add(NSLOCTEXT("AVVMEditorToolkit", "ItemRelationshipTags", "ItemRelationshipTags: Define single tag for item in storage, and Two tags for items with dependencies. Important : Storage are special case, and reference no tag."))
			.Add(NSLOCTEXT("AVVMEditorToolkit", "AttachmentDefinitions", "AttachmentDefinitions: Optional dependencies composing this item."))
		]
		+ SVerticalBox::Slot()
		.Padding(12.f)
		.AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.HAlign(EHorizontalAlignment::HAlign_Center)
				.VAlign(EVerticalAlignment::VAlign_Center)
				.ButtonColorAndOpacity(FLinearColor::Gray)
				.OnClicked(this, &SInventoryProviderFtueWindow::OnButtonClicked_AddItem)
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush("Icons.Plus"))
				]
			]
			+ SHorizontalBox::Slot()
			.Padding(12.f, 0.f)
			.AutoWidth()
			[
				SNew(SButton)
				.HAlign(EHorizontalAlignment::HAlign_Center)
				.VAlign(EVerticalAlignment::VAlign_Center)
				.ButtonColorAndOpacity(FLinearColor::Gray)
				.OnClicked(this, &SInventoryProviderFtueWindow::OnButtonClicked_RemoveItem)
				[
					SNew(SImage)
					.Image(FAppStyle::GetBrush("Icons.Minus"))
				]
			]
		]
		+ SVerticalBox::Slot()
		.Padding(12.f)
		.FillHeight(1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			[
				ListViewWidget.ToSharedRef()
			]
			+ SHorizontalBox::Slot()
			.Padding(12.f)
			.AutoWidth()
			[
				SNew(SBox)
				.WidthOverride(FOptionalSize(16))
				[
					ScrollBar.ToSharedRef()
				]
			]
		]
	];
}

void SInventoryProviderFtueWindow::SetInventoryProviderActorClass(const UClass* ProviderClass)
{
	// TODO @gdemers validate if we should require saving old context, before refreshing list
}

TMap<TSoftClassPtr<UItemObject>, FFtue_ItemObjectArray> SInventoryProviderFtueWindow::GenerateInventoryProviderFtue() const
{
	if (!ListViewWidget.IsValid())
	{
		return {};
	}

	const TArray<FName> SourceIds{ListViewWidget->GetItems()};

	TArray<const UInventoryProvider_ItemPropertyEditorObject*> ItemPropertyEditorObjects{};
	ItemPropertyEditorObjects.Reserve(SourceIds.Num());

	for (const auto SourceId : SourceIds)
	{
		const TSharedPtr<ITableRow> Widget = ListViewWidget->WidgetFromItem(SourceId);
		if (!Widget.IsValid())
		{
			continue;
		}

		const auto* RowEdit = static_cast<SInventoryProviderFtueRowEdit*>(Widget->GetContent().Get());
		if (RowEdit != nullptr)
		{
			ItemPropertyEditorObjects.Add(RowEdit->GetData());
		}
	}
	
	TMap<TSoftClassPtr<UItemObject>, int32/*Count*/> InstanceCounter{};

	TMap<TSoftClassPtr<UItemObject>, FFtue_ItemObjectArray> OutInventoryProviderFtue{};
	for (const auto* ItemPropertyEditorObject : ItemPropertyEditorObjects)
	{
		if (!IsValid(ItemPropertyEditorObject))
		{
			continue;
		}

		// @gdemers validate item relationship here!
		FDataValidationContext Context{};
		const EDataValidationResult Result = ItemPropertyEditorObject->IsDataValid(Context);
		if (Result != EDataValidationResult::Valid)
		{
			continue;
		}

		// @gdemers synchronous load but the resources internal are lightweight
		const auto* ItemDefinitionAsset = ItemPropertyEditorObject->ItemDefinition.LoadSynchronous();
		if (!IsValid(ItemDefinitionAsset))
		{
			continue;
		}

		int32& ItemRefCounter = ++InstanceCounter.FindOrAdd(ItemDefinitionAsset->GetItemObjectClass());
		if (!ensureAlwaysMsgf(ItemRefCounter >= 1, TEXT("Invalid Ref Counter.")) ||
			!ensureAlwaysMsgf(ItemRefCounter <= UAVVMOnlineEncodingUtils::GetRangeAsBitMask(GET_ELEMENT_INSTANCED_ID_BIT_RANGE), TEXT("Ref Counter out-of-range. Check duplication of references.")))
		{
			continue;
		}

		FFtue_ItemObjectArray& OutItemArray = OutInventoryProviderFtue.FindOrAdd(ItemDefinitionAsset->GetItemObjectClass());
		FFtue_ItemObjectProperties& OutItemValue = OutItemArray.Items.Add_GetRef({});
		OutItemValue.RelationshipTags = ItemPropertyEditorObject->ItemRelationshipTags;
		OutItemValue.InstancedId = ItemRefCounter;
		OutItemValue.StackCount = ItemPropertyEditorObject->StackSize;

		for (const auto& [AttachmentSlotTag, Value] : ItemPropertyEditorObject->AttachmentDefinitions)
		{
			if (!ensureAlwaysMsgf(AttachmentSlotTag.IsValid(), TEXT("Invalid AttachmentSlotTag.")))
			{
				continue;
			}

			const auto* AttachmentDefinitionAsset = Value.LoadSynchronous();
			if (!IsValid(AttachmentDefinitionAsset))
			{
				continue;
			}

			int32& AttachmentRefCounter = ++InstanceCounter.FindOrAdd(AttachmentDefinitionAsset->GetItemObjectClass());
			if (!ensureAlwaysMsgf(AttachmentRefCounter >= 1, TEXT("Invalid Ref Counter.")) ||
				!ensureAlwaysMsgf(AttachmentRefCounter <= UAVVMOnlineEncodingUtils::GetRangeAsBitMask(GET_ELEMENT_INSTANCED_ID_BIT_RANGE), TEXT("Ref Counter out-of-range. Check duplication of references.")))
			{
				continue;
			}

			constexpr int32 ImmutableStackCount{1};
			// @gdemers will always be an attachment tied to an item. See AVVMOnlineInventory.h for details.
			FFtue_ItemObjectArray& OutAttachmentArray = OutInventoryProviderFtue.FindOrAdd(AttachmentDefinitionAsset->GetItemObjectClass());
			FFtue_ItemObjectProperties& OutAttachmentValue = OutAttachmentArray.Items.Add_GetRef({});
			OutAttachmentValue.RelationshipTags.AddTag(TAG_INVENTORYSAMPLE_ITEM_RELATIONSHIP_ATTACHMENT);
			OutAttachmentValue.RelationshipTags.AddTag(TAG_INVENTORYSAMPLE_ITEM_RELATIONSHIP_ITEM);
			OutAttachmentValue.InstancedId = AttachmentRefCounter;
			OutAttachmentValue.StackCount = ImmutableStackCount;
		}
	}

	return OutInventoryProviderFtue;
}

bool SInventoryProviderFtueWindow::HasAnySources() const
{
	return (false == SourceEntries.IsEmpty());
}

TSharedRef<ITableRow> SInventoryProviderFtueWindow::OnGenerateRow(FName InItem, const TSharedRef<STableViewBase>& OwnerTable)
{
	TSharedPtr<STableRow<FName>> OutListTableRow{};
	SAssignNew(OutListTableRow, STableRow<FName>, OwnerTable)
	.Padding(12.f)
	[
		SNew(SInventoryProviderFtueRowEdit)
	];

	return OutListTableRow.ToSharedRef();
}

EVisibility SInventoryProviderFtueWindow::OnVisibilityChanged_ModeLegend() const
{
	return ListViewWidget.IsValid() && (ListViewWidget->GetItems().Num() > 0) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
}

FReply SInventoryProviderFtueWindow::OnButtonClicked_AddItem()
{
	if (!ListViewWidget.IsValid())
	{
		return FReply::Unhandled();
	}

	static int32 GlobalId{INDEX_NONE};

	const FName NewEntry{FName(FString::Printf(TEXT("Item%d"), ++GlobalId))};
	SourceEntries.Add(NewEntry);
	if (ListViewWidget.IsValid())
	{
		ListViewWidget->GenerateNewWidget(NewEntry);
		ListViewWidget->RequestListRefresh();
	}

	return FReply::Handled();
}

FReply SInventoryProviderFtueWindow::OnButtonClicked_RemoveItem()
{
	if (!ListViewWidget.IsValid() || ListViewWidget->GetSelectedItems().IsEmpty())
	{
		return FReply::Unhandled();
	}

	const TArray<FName> SourceIds{ListViewWidget->GetSelectedItems()};

	TArray<FString> OutItem{};
	OutItem.Reserve(SourceIds.Num());

	for (const FName SourceId : SourceIds)
	{
		const TSharedPtr<ITableRow> Widget = ListViewWidget->WidgetFromItem(SourceId);
		if (!Widget.IsValid())
		{
			continue;
		}

		const auto* RowEdit = static_cast<SInventoryProviderFtueRowEdit*>(Widget->GetContent().Get());
		if (RowEdit != nullptr)
		{
			OutItem.Add(RowEdit->GetNamePretty());
		}
	}

	FFormatNamedArguments Args{};
	Args.Add("Elements", FText::FromString(FString::Join(OutItem, TEXT(", "))));
	const FText Msg = FText::Format(NSLOCTEXT("AVVMEditorToolkit", "Warning_RemovingEntries", "You are about to delete the following entries.\n\n{Elements}\n\nPlease confirm selection."), Args);

	const EAppReturnType::Type Response = FMessageDialog::Open(EAppMsgCategory::Info, EAppMsgType::YesNo, Msg, NSLOCTEXT("AVVMEditorToolkit", "Warning", "Warning"));
	if (Response != EAppReturnType::Yes)
	{
		return FReply::Unhandled();
	}

	for (const FName SourceId : SourceIds)
	{
		SourceEntries.RemoveSingleSwap(SourceId);
	}

	ListViewWidget->RequestListRefresh();
	return FReply::Unhandled();
}
