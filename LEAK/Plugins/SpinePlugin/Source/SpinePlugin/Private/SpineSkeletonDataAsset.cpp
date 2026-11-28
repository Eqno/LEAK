/******************************************************************************
 * Spine Runtimes License Agreement
 * Last updated January 1, 2020. Replaces all prior versions.
 *
 * Copyright (c) 2013-2020, Esoteric Software LLC
 *
 * Integration of the Spine Runtimes into software or otherwise creating
 * derivative works of the Spine Runtimes is permitted under the terms and
 * conditions of Section 2 of the Spine Editor License Agreement:
 * http://esotericsoftware.com/spine-editor-license
 *
 * Otherwise, it is permitted to integrate the Spine Runtimes into software
 * or otherwise create derivative works of the Spine Runtimes (collectively,
 * "Products"), provided that each user of the Products must obtain their own
 * Spine Editor license and redistribution of the Products in any form must
 * include this license and copyright notice.
 *
 * THE SPINE RUNTIMES ARE PROVIDED BY ESOTERIC SOFTWARE LLC "AS IS" AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL ESOTERIC SOFTWARE LLC BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES,
 * BUSINESS INTERRUPTION, OR LOSS OF USE, DATA, OR PROFITS) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THE SPINE RUNTIMES, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *****************************************************************************/

#include "SpinePluginPrivatePCH.h"
#if WITH_EDITORONLY_DATA
#include "EditorFramework/AssetImportData.h"
#include "UObject/AssetRegistryTagsContext.h"
#endif
#include "spine/spine.h"
#include <string.h>
#include <string>
#include <stdlib.h>
#include "Runtime/Core/Public/Misc/MessageDialog.h"

#define LOCTEXT_NAMESPACE "Spine"

using namespace spine;

FName USpineSkeletonDataAsset::GetSkeletonDataFileName () const {
#if WITH_EDITORONLY_DATA
	TArray<FString> files;
	if (importData) importData->ExtractFilenames(files);
	if (files.Num() > 0) return FName(*files[0]);
	else return skeletonDataFileName;
#else
	return skeletonDataFileName;
#endif
}

#if WITH_EDITORONLY_DATA

void USpineSkeletonDataAsset::SetSkeletonDataFileName (const FName &SkeletonDataFileName) {
	importData->UpdateFilenameOnly(SkeletonDataFileName.ToString());
	TArray<FString> files;
	importData->ExtractFilenames(files);
	if (files.Num() > 0) this->skeletonDataFileName = FName(*files[0]);
}

void USpineSkeletonDataAsset::PostInitProperties () {
	if (!HasAnyFlags(RF_ClassDefaultObject)) importData = NewObject<UAssetImportData>(this, TEXT("AssetImportData"));
	Super::PostInitProperties();
}

void USpineSkeletonDataAsset::GetAssetRegistryTags (FAssetRegistryTagsContext Context) const {
	if (importData) {
		Context.AddTag(FAssetRegistryTag(SourceFileTagName(), importData->GetSourceData().ToJson(), FAssetRegistryTag::TT_Hidden) );
	}
	
	Super::GetAssetRegistryTags(Context);
}

void USpineSkeletonDataAsset::Serialize (FArchive& Ar) {
	Super::Serialize(Ar);
	if (Ar.IsLoading() && Ar.UEVer() < VER_UE4_ASSET_IMPORT_DATA_AS_JSON && !importData)
		importData = NewObject<UAssetImportData>(this, TEXT("AssetImportData"));
	LoadInfo();
}

#endif

void USpineSkeletonDataAsset::ClearNativeData() {
	for (auto &pair : atlasToNativeData) {
		if (pair.Value.skeletonData) delete pair.Value.skeletonData;
		if (pair.Value.animationStateData) delete pair.Value.animationStateData;
	}
	atlasToNativeData.Empty();
}

void USpineSkeletonDataAsset::BeginDestroy () {
	ClearNativeData();

	Super::BeginDestroy();
}

class SP_API NullAttachmentLoader : public AttachmentLoader {
public:

	virtual RegionAttachment* newRegionAttachment(Skin& skin, const String& name, const String& path) {
		return new(__FILE__, __LINE__) RegionAttachment(name);
	}

	virtual MeshAttachment* newMeshAttachment(Skin& skin, const String& name, const String& path) {
		return new(__FILE__, __LINE__) MeshAttachment(name);
	}

	virtual BoundingBoxAttachment* newBoundingBoxAttachment(Skin& skin, const String& name) {
		return new(__FILE__, __LINE__) BoundingBoxAttachment(name);
	}

	virtual PathAttachment* newPathAttachment(Skin& skin, const String& name) {
		return new(__FILE__, __LINE__) PathAttachment(name);
	}

	virtual PointAttachment* newPointAttachment(Skin& skin, const String& name) {
		return new(__FILE__, __LINE__) PointAttachment(name);
	}

	virtual ClippingAttachment* newClippingAttachment(Skin& skin, const String& name) {
		return new(__FILE__, __LINE__) ClippingAttachment(name);
	}

	virtual void configureAttachment(Attachment* attachment) {

	}
};

void USpineSkeletonDataAsset::SetRawData(TArray<uint8> &Data) {
	this->rawData.Empty();
	this->rawData.Append(Data);
	if (skeletonDataFileName.ToString().EndsWith(TEXT(".json")) && (rawData.IsEmpty() || rawData.Last() != 0)) rawData.Add(0);

	ClearNativeData();

	LoadInfo();
}

static bool checkVersion(const char* version) {
	return version && strncmp(version, "3.8.", 4) == 0 && atoi(version + 4) >= 12;
}

static bool checkJson(const char* jsonData) {
	Json json(jsonData);
	Json* skeleton = Json::getItem(&json, "skeleton");
	if (!skeleton) return false;
	const char* version = Json::getString(skeleton, "spine", 0);
	if (!version) return false;

	return checkVersion(version);
}

// Spine binary strings store a varint byte count including an implicit terminator.
static bool ReadHeaderString(const char*& cursor, const char* end, FAnsiStringView& value) {
	uint32 size = 0;
	for (int shift = 0; shift <= 28 && cursor < end; shift += 7) {
		const uint8 byte = static_cast<uint8>(*cursor++);
		if (shift == 28 && byte > 0x0f) return false;
		size |= static_cast<uint32>(byte & 0x7f) << shift;
		if ((byte & 0x80) == 0) {
			const uint32 length = size ? size - 1 : 0;
			if (length > static_cast<uint32>(end - cursor)) return false;
			value = FAnsiStringView(cursor, static_cast<int32>(length));
			cursor += length;
			return true;
		}
	}
	return false;
}

static bool checkBinary(const char* cursor, int length) {
	if (!cursor || length == 0) return false;
	const char* end = cursor + length;
	FAnsiStringView hash, version;
	if (!ReadHeaderString(cursor, end, hash) || !ReadHeaderString(cursor, end, version)) return false;
	return checkVersion(*FAnsiString(version));
}

void USpineSkeletonDataAsset::LoadInfo() {
#if WITH_EDITORONLY_DATA
	int dataLen = rawData.Num();
	if (dataLen == 0) return;
	NullAttachmentLoader loader;
	SkeletonData* skeletonData = nullptr;
	if (skeletonDataFileName.ToString().EndsWith(TEXT(".json"))) {
		SkeletonJson* json = new (__FILE__, __LINE__) SkeletonJson(&loader);
		if(checkJson((const char*)rawData.GetData())) skeletonData = json->readSkeletonData((const char*)rawData.GetData());
		if (!skeletonData) {
			FMessageDialog::Debugf(FText::FromString(FString("Couldn't load skeleton data and/or atlas. Please ensure the version of your exported data matches your runtime version.\n\n") + skeletonDataFileName.GetPlainNameString() + FString("\n\n") + UTF8_TO_TCHAR(json->getError().buffer())));
			UE_LOG(SpineLog, Error, TEXT("Couldn't load skeleton data and atlas: %s"), UTF8_TO_TCHAR(json->getError().buffer()));
		}
		delete json;
	}
	else {
		SkeletonBinary* binary = new (__FILE__, __LINE__) SkeletonBinary(&loader);
		if (checkBinary((const char*)rawData.GetData(), (int)rawData.Num())) skeletonData = binary->readSkeletonData((const unsigned char*)rawData.GetData(), (int)rawData.Num());
		if (!skeletonData) {
			FMessageDialog::Debugf(FText::FromString(FString("Couldn't load skeleton data and/or atlas. Please ensure the version of your exported data matches your runtime version.\n\n") + skeletonDataFileName.GetPlainNameString() + FString("\n\n") + UTF8_TO_TCHAR(binary->getError().buffer())));
			UE_LOG(SpineLog, Error, TEXT("Couldn't load skeleton data and atlas: %s"), UTF8_TO_TCHAR(binary->getError().buffer()));
		}
		delete binary;
	}
	if (skeletonData) {
		Bones.Empty();
		for (int i = 0; i < skeletonData->getBones().size(); i++)
			Bones.Add(UTF8_TO_TCHAR(skeletonData->getBones()[i]->getName().buffer()));
		Skins.Empty();
		for (int i = 0; i < skeletonData->getSkins().size(); i++)
			Skins.Add(UTF8_TO_TCHAR(skeletonData->getSkins()[i]->getName().buffer()));
		Slots.Empty();
		for (int i = 0; i < skeletonData->getSlots().size(); i++)
			Slots.Add(UTF8_TO_TCHAR(skeletonData->getSlots()[i]->getName().buffer()));
		Animations.Empty();
		for (int i = 0; i < skeletonData->getAnimations().size(); i++)
			Animations.Add(UTF8_TO_TCHAR(skeletonData->getAnimations()[i]->getName().buffer()));
		Events.Empty();
		for (int i = 0; i < skeletonData->getEvents().size(); i++)
			Events.Add(UTF8_TO_TCHAR(skeletonData->getEvents()[i]->getName().buffer()));
		delete skeletonData;
	}
#endif
}

SkeletonData* USpineSkeletonDataAsset::GetSkeletonData (Atlas* Atlas) {
	SkeletonData* skeletonData = nullptr;
	AnimationStateData* animationStateData = nullptr;
	if (atlasToNativeData.Contains(Atlas)) {
		skeletonData = atlasToNativeData[Atlas].skeletonData;
		animationStateData = atlasToNativeData[Atlas].animationStateData;
	}

	if (!skeletonData) {		
		int dataLen = rawData.Num();
		if (skeletonDataFileName.ToString().EndsWith(TEXT(".json"))) {
			SkeletonJson* json = new (__FILE__, __LINE__) SkeletonJson(Atlas);
			if (checkJson((const char*)rawData.GetData())) skeletonData = json->readSkeletonData((const char*)rawData.GetData());
			if (!skeletonData) {
#if WITH_EDITORONLY_DATA
				FMessageDialog::Debugf(FText::FromString(FString("Couldn't load skeleton data and/or atlas. Please ensure the version of your exported data matches your runtime version.\n\n") + skeletonDataFileName.GetPlainNameString() + FString("\n\n") + UTF8_TO_TCHAR(json->getError().buffer())));
#endif
				UE_LOG(SpineLog, Error, TEXT("Couldn't load skeleton data and atlas: %s"), UTF8_TO_TCHAR(json->getError().buffer()));
			}
			delete json;
		} else {
			SkeletonBinary* binary = new (__FILE__, __LINE__) SkeletonBinary(Atlas);
			if (checkBinary((const char*)rawData.GetData(), (int)rawData.Num())) skeletonData = binary->readSkeletonData((const unsigned char*)rawData.GetData(), (int)rawData.Num());
			if (!skeletonData) {
#if WITH_EDITORONLY_DATA
				FMessageDialog::Debugf(FText::FromString(FString("Couldn't load skeleton data and/or atlas. Please ensure the version of your exported data matches your runtime version.\n\n") + skeletonDataFileName.GetPlainNameString() + FString("\n\n") + UTF8_TO_TCHAR(binary->getError().buffer())));
#endif
				UE_LOG(SpineLog, Error, TEXT("Couldn't load skeleton data and atlas: %s"), UTF8_TO_TCHAR(binary->getError().buffer()));
			}
			delete binary;
		}

		if (skeletonData) {
			animationStateData = new (__FILE__, __LINE__) AnimationStateData(skeletonData);
			SetMixes(animationStateData);
			atlasToNativeData.Add(Atlas, { skeletonData, animationStateData });
		}
	}

	return skeletonData;
}

void USpineSkeletonDataAsset::SetMixes(AnimationStateData* animationStateData) {
	for (auto& data : MixData) {
		if (!data.From.IsEmpty() && !data.To.IsEmpty()) {
			animationStateData->setMix(TCHAR_TO_UTF8(*data.From), TCHAR_TO_UTF8(*data.To), data.Mix);
		}
	}
	animationStateData->setDefaultMix(DefaultMix);
}

AnimationStateData* USpineSkeletonDataAsset::GetAnimationStateData(Atlas* atlas) {
	return atlasToNativeData.Contains(atlas) ? atlasToNativeData[atlas].animationStateData : nullptr;
}

void USpineSkeletonDataAsset::SetMix(const FString& from, const FString& to, float mix) {
	FSpineAnimationStateMixData data;
	data.From = from;
	data.To = to;
	data.Mix = mix;	
	this->MixData.Add(data);
	for (auto &pair : atlasToNativeData) {
		SetMixes(pair.Value.animationStateData);
	}
}

float USpineSkeletonDataAsset::GetMix(const FString& from, const FString& to) {
	for (auto& data : MixData) {
		if (data.From.Equals(from) && data.To.Equals(to)) return data.Mix;
	}
	return 0;
}

#undef LOCTEXT_NAMESPACE
