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

#include "Data/InventoryProviderTableRow.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/Views/SListView.h"

class UItemObject;

/**
 *	Class description:
 *	
 *	SInventoryProviderFtueWindow is a section widget that define a list of items
 *	that compose an Inventory Provider ftue inventory content.
 */
class INVENTORYSAMPLEEDITOR_API SInventoryProviderFtueWindow : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInventoryProviderFtueWindow){}
	SLATE_END_ARGS()

	/** Constructs this widget with InArgs */
	void Construct(const FArguments& InArgs);
	void SetInventoryProviderActorClass(const UClass* ProviderClass);
	
	TMap<TSoftClassPtr<UItemObject>, FFtue_ItemObjectArray> GenerateInventoryProviderFtue() const;
	bool HasAnySources() const;

private:
	TSharedRef<ITableRow> OnGenerateRow(FName InItem, const TSharedRef<STableViewBase>& OwnerTable);
	
	EVisibility OnVisibilityChanged_ModeLegend() const;
	
	FReply OnButtonClicked_AddItem();
	FReply OnButtonClicked_RemoveItem();

	TSharedPtr<SListView<FName>> ListViewWidget{nullptr};
	TSharedPtr<SScrollBar> ScrollBar{nullptr};
	TArray<FName> SourceEntries{};
};
