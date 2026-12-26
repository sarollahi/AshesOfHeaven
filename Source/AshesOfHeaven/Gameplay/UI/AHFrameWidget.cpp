#include "Gameplay/UI/AHFrameWidget.h"

#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"

namespace
{
	/** In the order of EAHStoryImage, made by Scripts/AuthorStoryPictures.py. */
	const TCHAR* const StoryImagePaths[] =
	{
		TEXT("/Game/Ashes/Story/T_Erebus.T_Erebus"),
		TEXT("/Game/Ashes/Story/T_ErebusFire.T_ErebusFire"),
		TEXT("/Game/Ashes/Story/T_ErebusBurnt.T_ErebusBurnt"),
		TEXT("/Game/Ashes/Story/T_ErebusFleet.T_ErebusFleet"),
		TEXT("/Game/Ashes/Story/T_ColonyLit.T_ColonyLit"),
		TEXT("/Game/Ashes/Story/T_ColonyDark.T_ColonyDark"),
		TEXT("/Game/Ashes/Story/T_ColonyFire.T_ColonyFire"),
	};
	static_assert(UE_ARRAY_COUNT(StoryImagePaths) == static_cast<int32>(EAHStoryImage::Plain), "Every picture has a file");

	UTexture2D* MakeStoryFill()
	{
		UTexture2D* Texture = UTexture2D::CreateTransient(4, 4, PF_B8G8R8A8);
		if (!Texture)
		{
			return nullptr;
		}
		Texture->SRGB = true;
		Texture->NeverStream = true;
		FTexturePlatformData* Platform = Texture->GetPlatformData();
		void* Target = Platform->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memset(Target, 0xFF, 4 * 4 * sizeof(FColor));
		Platform->Mips[0].BulkData.Unlock();
		Texture->UpdateResource();
		return Texture;
	}
}

void UAHFrameWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!FillTexture && FApp::CanEverRender())
	{
		FillTexture = MakeStoryFill();
		if (FillTexture)
		{
			FillBrush.DrawAs = ESlateBrushDrawType::Image;
			FillBrush.SetResourceObject(FillTexture);
			FillBrush.ImageSize = FVector2f(4.0f, 4.0f);
		}
	}
	if (bShowsImages && Images.IsEmpty() && FApp::CanEverRender())
	{
		for (const TCHAR* Path : StoryImagePaths)
		{
			UTexture2D* Image = LoadObject<UTexture2D>(nullptr, Path);
			Images.Add(Image);
			FSlateBrush& Brush = ImageBrushes.AddDefaulted_GetRef();
			Brush.DrawAs = ESlateBrushDrawType::Image;
			if (Image)
			{
				Brush.SetResourceObject(Image);
				Brush.ImageSize = FVector2f(static_cast<float>(Image->GetSizeX()), static_cast<float>(Image->GetSizeY()));
			}
		}
	}
}

int32 UAHFrameWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	// The HUD steps aside for a menu by turning transparent, so what is drawn here has to follow.
	const float Opacity = InWidgetStyle.GetColorAndOpacityTint().A;
	if (Opacity <= 0.0f)
	{
		return Layer;
	}
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(FillBrush);
	if (!Handle.IsValid())
	{
		if (bCoversLevel)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, ++Layer, AllottedGeometry.ToPaintGeometry(),
				FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, FLinearColor::Black);
		}
		return Layer;
	}

	Picture.Size = FVector2f(AllottedGeometry.GetLocalSize());
	Picture.Clear();
	DrawFrame(Picture);

	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	const auto Put = [&](const FSlateResourceHandle& Surface, const TArray<FAHStoryVertex>& Points, const TArray<uint32>& Corners)
	{
		TArray<FSlateVertex> Vertices;
		Vertices.Reserve(Points.Num());
		for (const FAHStoryVertex& Point : Points)
		{
			const FLinearColor Color(Point.Color.R, Point.Color.G, Point.Color.B, FMath::Clamp(Point.Color.A, 0.0f, 1.0f) * Opacity);
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point.At, Point.Place, Color.ToFColor(true)));
		}
		TArray<SlateIndex> Indices;
		Indices.Reserve(Corners.Num());
		for (const uint32 Corner : Corners)
		{
			Indices.Add(static_cast<SlateIndex>(Corner));
		}
		FSlateDrawElement::MakeCustomVerts(OutDrawElements, ++Layer, Surface, Vertices, Indices, nullptr, 0, 0);
	};
	for (const FAHStoryLayer& Sheet : Picture.Layers)
	{
		if (Sheet.Image == EAHStoryImage::Plain)
		{
			Put(Handle, Sheet.Vertices, Sheet.Indices);
			continue;
		}
		const int32 Index = static_cast<int32>(Sheet.Image);
		if (!Images.IsValidIndex(Index) || !Images[Index])
		{
			continue;
		}
		const FSlateResourceHandle Surface = FSlateApplication::Get().GetRenderer()->GetResourceHandle(ImageBrushes[Index]);
		if (Surface.IsValid())
		{
			Put(Surface, Sheet.Vertices, Sheet.Indices);
		}
	}
	if (Picture.Indices.Num() > 0)
	{
		Put(Handle, Picture.Vertices, Picture.Indices);
	}
	++Layer;
	for (const FAHStoryText& Text : Picture.Texts)
	{
		PaintText(OutDrawElements, Layer, AllottedGeometry, Text, Opacity);
	}
	return Layer;
}

void UAHFrameWidget::PaintText(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FAHStoryText& Text, float Opacity) const
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Text.bBold ? "Bold" : "Regular", Text.Size);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

	TArray<FString> Lines;
	if (Text.Width > 0.0f)
	{
		TArray<FString> Words;
		Text.Value.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && Measure->Measure(Longer, Font).X > Text.Width)
			{
				Lines.Add(Line);
				Line = Word;
			}
			else
			{
				Line = Longer;
			}
		}
		Lines.Add(Line);
	}
	else
	{
		Lines.Add(Text.Value);
	}

	const float Step = static_cast<float>(Measure->GetMaxCharacterHeight(Font)) * 1.06f;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FVector2f Extent(Measure->Measure(Lines[Index], Font));
		const FVector2f At(Text.At.X - Extent.X * Text.Align, Text.At.Y + Step * static_cast<float>(Index));
		FSlateDrawElement::MakeText(OutDrawElements, LayerId, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
			Lines[Index], Font, ESlateDrawEffect::None, FLinearColor(Text.Color.R, Text.Color.G, Text.Color.B, Text.Color.A * Opacity));
	}
}
