// -RvFillCard=N: for tests on a small card. N MB of the graphics card are taken and used in each frame, so the rest of the game has to do with what is left. See Docs/quality.md.
#include "RvPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Misc/CommandLine.h"
#include "RenderingThread.h"
#include "RHICommandList.h"
#include "TextureResource.h"

void RvFillCard()
{
	static const int32 Asked = [] { int32 N = 0; FParse::Value(FCommandLine::Get(), TEXT("RvFillCard="), N); return N; }();
	if (Asked <= 0) return;
	constexpr int32 SIDE = 4096, MB = 256; // 16 bytes for each point.
	static TArray<UTextureRenderTarget2D*> All;
	if (All.IsEmpty())
	{
		/* The last one is tiny: one point of each large one goes there. */
		for (int32 i = 0; i <= Asked / MB; i++)
		{
			UTextureRenderTarget2D* T = NewObject<UTextureRenderTarget2D>();
			T->AddToRoot();
			T->ClearColor = FLinearColor::Black;
			T->InitCustomFormat(i < Asked / MB ? SIDE : 4, i < Asked / MB ? SIDE : 4, PF_A32B32G32R32F, true);
			T->UpdateResourceImmediate(true);
			All.Add(T);
		}
		UE_LOG(LogTemp, Display, TEXT("The card is filled: %d MB are taken by -RvFillCard."), (All.Num() - 1) * MB);
	}
	/* What no command uses, Unreal and Windows move to the memory of the computer first. So each large one is used in each frame, as little as can be. */
	TArray<FTextureRenderTargetResource*> Of;
	for (UTextureRenderTarget2D* T : All) Of.Add(T->GameThread_GetRenderTargetResource());
	ENQUEUE_RENDER_COMMAND(RvFill)([Of = MoveTemp(Of)](FRHICommandListImmediate& RHICmdList) {
		FRHITexture* To = Of.Last() ? Of.Last()->TextureRHI.GetReference() : nullptr;
		if (!To) return;
		FRHICopyTextureInfo One;
		One.Size = FIntVector(1, 1, 1);
		RHICmdList.Transition(FRHITransitionInfo(To, ERHIAccess::CopyDest));
		for (int32 i = 0; i + 1 < Of.Num(); i++)
		{
			FRHITexture* From = Of[i] ? Of[i]->TextureRHI.GetReference() : nullptr;
			if (!From) continue;
			RHICmdList.Transition(FRHITransitionInfo(From, ERHIAccess::CopySrc));
			RHICmdList.CopyTexture(From, To, One);
			RHICmdList.Transition(FRHITransitionInfo(From, ERHIAccess::SRVMask));
		}
		RHICmdList.Transition(FRHITransitionInfo(To, ERHIAccess::SRVMask));
	});
}
