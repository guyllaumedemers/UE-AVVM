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
#include "InventoryProviderFtueRowEdit.h"

#include "PropertyCustomizationHelpers.h"
#include "Modules/ModuleManager.h"

#if WITH_EDITOR
EDataValidationResult UInventoryProvider_ItemPropertyEditorObject::IsDataValid(class FDataValidationContext& Context) const
{
	// TODO @gdemers validate item relationship here!
	return Super::IsDataValid(Context);
}
#endif

void SInventoryProviderFtueRowEdit::Construct(const FArguments& InArgs)
{
	TSharedPtr<IDetailsView> ItemArrayDetailView{nullptr};
	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor") && !DependentAttachmentProperties.IsValid())
	{
		FDetailsViewArgs DetailsViewArgs{};
		DetailsViewArgs.bAllowSearch = false;
		DetailsViewArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		DetailsViewArgs.bAllowFavoriteSystem = false;

		DependentAttachmentProperties = TStrongObjectPtr(NewObject<UInventoryProvider_ItemPropertyEditorObject>());
		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		ItemArrayDetailView = PropertyModule.CreateDetailView(DetailsViewArgs);
		ItemArrayDetailView->SetObject(DependentAttachmentProperties.Get());
	}

	ChildSlot
	[
		ItemArrayDetailView.ToSharedRef()
	];
}

const UInventoryProvider_ItemPropertyEditorObject* SInventoryProviderFtueRowEdit::GetData() const
{
	return DependentAttachmentProperties.Get();
}

FString SInventoryProviderFtueRowEdit::GetNamePretty() const
{
	return DependentAttachmentProperties.IsValid() ? DependentAttachmentProperties->ItemDefinition.GetAssetName() : FString{};
}
