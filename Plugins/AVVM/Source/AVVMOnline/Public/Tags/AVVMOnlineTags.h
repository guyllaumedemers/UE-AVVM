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
#include "NativeGameplayTags.h"

// @gdemers tags to map Tag to UObject impl returning collection of integer bitmask.
// Used to inject stub data to external system, simulating backend hooks.
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_INVENTORY);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_SKINS);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_CHARMS);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_SKILLS);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_INVENTORY_DEPENDENCY_GRAPH);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_PRESET_LOADOUT);
AVVMONLINE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(TAG_AVVMONLINE_BACKEND_STUB_SKILL_DEPENDENCY_GRAPH);
