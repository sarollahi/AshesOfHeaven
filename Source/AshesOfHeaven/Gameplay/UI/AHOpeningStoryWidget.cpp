#include "Gameplay/UI/AHOpeningStoryWidget.h"

#include "AshesOfHeavenPlayerController.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Misc/App.h"
#include "Rendering/DrawElements.h"
#include "Rendering/RenderingCommon.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "TextureResource.h"

namespace
{
	/** A press that belongs to the menu must not already turn the first page. */
	constexpr float StoryDeafSeconds = 0.4f;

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

UAHOpeningStoryWidget::UAHOpeningStoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
	NextHint = TEXT("SPACE   NEXT");
	SkipHint = TEXT("ESC   SKIP STORY");
}

void UAHOpeningStoryWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);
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
	const AAshesOfHeavenPlayerController* Controller = Cast<AAshesOfHeavenPlayerController>(GetOwningPlayer());
	if (Controller && Controller->ShouldUseTouchControls())
	{
		NextHint = TEXT("TAP   NEXT");
		SkipHint = TEXT("SKIP STORY");
	}
}

void UAHOpeningStoryWidget::Advance(float Seconds)
{
	if (IsFinished())
	{
		return;
	}
	Time += FMath::Max(0.0f, Seconds);
	AHOpeningStory::FindScene(Time, Scene, Local);
}

void UAHOpeningStoryWidget::NextScene()
{
	if (!IsFinished())
	{
		Time = AHOpeningStory::GetSceneStart(Scene + 1);
		AHOpeningStory::FindScene(Time, Scene, Local);
	}
}

void UAHOpeningStoryWidget::Skip()
{
	if (!IsFinished())
	{
		bSkipped = true;
		Time = AHOpeningStory::GetLength();
		AHOpeningStory::FindScene(Time, Scene, Local);
	}
}

FReply UAHOpeningStoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (InKeyEvent.IsRepeat() || Time < StoryDeafSeconds)
	{
		return FReply::Handled();
	}
	if (Key.IsGamepadKey())
	{
		NextHint = TEXT("A   NEXT");
		SkipHint = TEXT("B   SKIP STORY");
	}
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		Skip();
	}
	else if (Key == EKeys::SpaceBar || Key == EKeys::Enter || Key == EKeys::Right || Key == EKeys::E
		|| Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Gamepad_DPad_Right)
	{
		NextScene();
	}
	return FReply::Handled();
}

FReply UAHOpeningStoryWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Time < StoryDeafSeconds)
	{
		return FReply::Handled();
	}
	// The corner that says so skips; a touch arrives here as well.
	const FVector2f At(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	const FVector2f Size(InGeometry.GetLocalSize());
	if (AHStoryPainter::IsOnSkip(Size, At))
	{
		Skip();
	}
	else
	{
		NextScene();
	}
	return FReply::Handled();
}

int32 UAHOpeningStoryWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(FillBrush);
	if (!Handle.IsValid())
	{
		// The first frame, before the texture is ready: nothing of the level may show through.
		FSlateDrawElement::MakeBox(OutDrawElements, ++Layer, AllottedGeometry.ToPaintGeometry(),
			FCoreStyle::Get().GetBrush("GenericWhiteBox"), ESlateDrawEffect::None, FLinearColor::Black);
		return Layer;
	}

	Frame.Size = FVector2f(AllottedGeometry.GetLocalSize());
	AHStoryPainter::Paint(Frame, Scene, Local, NextHint, SkipHint);

	const FSlateRenderTransform& Transform = AllottedGeometry.GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Vertices;
	Vertices.Reserve(Frame.Vertices.Num());
	for (const FAHStoryVertex& Vertex : Frame.Vertices)
	{
		const FLinearColor Color(Vertex.Color.R, Vertex.Color.G, Vertex.Color.B, FMath::Clamp(Vertex.Color.A, 0.0f, 1.0f));
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Vertex.At, FVector2f(0.5f, 0.5f), Color.ToFColor(true)));
	}
	TArray<SlateIndex> Indices;
	Indices.Reserve(Frame.Indices.Num());
	for (const uint32 Index : Frame.Indices)
	{
		Indices.Add(static_cast<SlateIndex>(Index));
	}
	FSlateDrawElement::MakeCustomVerts(OutDrawElements, ++Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	++Layer;
	for (const FAHStoryText& Text : Frame.Texts)
	{
		PaintText(OutDrawElements, Layer, AllottedGeometry, Text);
	}
	return Layer;
}

void UAHOpeningStoryWidget::PaintText(FSlateWindowElementList& OutDrawElements, int32 LayerId, const FGeometry& Geometry, const FAHStoryText& Text) const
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
			Lines[Index], Font, ESlateDrawEffect::None, Text.Color);
	}
}
