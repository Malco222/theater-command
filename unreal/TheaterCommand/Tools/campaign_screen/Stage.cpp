// The stage the game's screen stands on here: the window, the camera's eye, the pictures it loads, and the few answers of the
// table (the 3D map, which is not drawn) that the screen cannot do without. What the table and the battles are asked beside
// that is answered by stand-ins.py with nothing.
#include "Campaign/CampaignCameraPawn.h"
#include "Campaign/CampaignFlags.h"
#include "Campaign/CampaignMapActor.h"
#include "Campaign/TheaterSpeed.h"
#include "Slate.h"
#include "Stage.h"
#include "Things.h"
#include <png.h>

FStageWindow StageWindow;
static UEngine TheEngine;
UEngine* GEngine = &TheEngine;

FString PlainFace(const TCHAR*) { return TEXT("Content/Fonts/PTSerif-Regular.ttf"); }

// ---- the window ----
FIntPoint FViewport::GetSizeXY() const { return FIntPoint(StageWindow.W, StageWindow.H); }
void UGameViewportClient::GetViewportSize(FVector2D& Out) const { Out = FVector2D(StageWindow.W, StageWindow.H); }
bool UGameViewportClient::GetMousePosition(FVector2D& Out) const
{
	Out = FVector2D(FSlateApplication::Get().Pointer);
	return Out.X >= 0;
}
TSharedPtr<SWindow> UGameViewportClient::GetWindow() const { return StageWindow.Window; }
TSharedPtr<SViewport> UGameViewportClient::GetGameViewportWidget() const { return StageWindow.View; }
void UGameViewportClient::AddViewportWidgetContent(TSharedRef<SWidget> What, int32 Order)
{
	StageWindow.Laid->AddSlot(Order)[What];
}
void UGameViewportClient::RemoveViewportWidgetContent(TSharedRef<SWidget> What) { StageWindow.Laid->RemoveSlot(What); }

// ---- the eye ----
static const ACampaignCameraPawn* EyeOf(const AActor* A) { return dynamic_cast<const ACampaignCameraPawn*>(A); }
FRotator APlayerCameraManager::GetCameraRotation() const
{
	const ACampaignCameraPawn* Eye = Of ? EyeOf(Of->GetPawn()) : nullptr;
	return Eye ? FRotator(Eye->GetPitch(), Eye->GetYaw(), 0) : FRotator(-60, 0, 0);
}
FVector APlayerCameraManager::GetCameraLocation() const
{
	const ACampaignCameraPawn* Eye = Of ? EyeOf(Of->GetPawn()) : nullptr;
	return Eye ? Eye->GetActorLocation() - GetCameraRotation().Vector() * Eye->GetDistance() : FVector(0, 0, 10000);
}
float APlayerCameraManager::GetFOVAngle() const
{
	const ACampaignCameraPawn* Eye = Of ? EyeOf(Of->GetPawn()) : nullptr;
	return Eye ? Eye->GetHorizontalFov() : 42.0f;
}
/** The three directions of the eye, and how far off a picture of one unit a point stands. */
struct FStageEye
{
	FVector From, Ahead, Right, Up;
	double Focal;
	explicit FStageEye(const APlayerController* Hand)
	{
		const APlayerCameraManager* M = Hand->PlayerCameraManager.Get();
		From = M->GetCameraLocation();
		const FRotator R = M->GetCameraRotation();
		Ahead = R.Vector();
		Right = FVector(0, 0, 1) ^ Ahead;
		Right = Right / std::max(Right.Size(), 1e-9);
		Up = Ahead ^ Right;
		Focal = StageWindow.W * 0.5 / std::tan(M->GetFOVAngle() * 0.5 * 3.14159265358979 / 180);
	}
	bool Project(const FVector& At, FVector2D& Out) const
	{
		const FVector D = At - From;
		const double Z = D | Ahead;
		if (Z <= 1) return false;
		Out = FVector2D(StageWindow.W * 0.5 + (D | Right) / Z * Focal, StageWindow.H * 0.5 - (D | Up) / Z * Focal);
		return true;
	}
	void Deproject(double X, double Y, FVector& At, FVector& Way) const
	{
		At = From;
		Way = Ahead * Focal + Right * (X - StageWindow.W * 0.5) - Up * (Y - StageWindow.H * 0.5);
		Way = Way / Way.Size();
	}
};
bool APlayerController::ProjectWorldLocationToScreen(const FVector& At, FVector2D& Out, bool) const { return FStageEye(this).Project(At, Out); }
bool APlayerController::DeprojectScreenPositionToWorld(float X, float Y, FVector& From, FVector& Way) const
{
	FStageEye(this).Deproject(X, Y, From, Way);
	return true;
}
bool APlayerController::DeprojectMousePositionToWorld(FVector& From, FVector& Way) const
{
	const FSlateVec P = FSlateApplication::Get().Pointer;
	return P.X >= 0 && DeprojectScreenPositionToWorld((float)P.X, (float)P.Y, From, Way);
}
bool APlayerController::GetMousePosition(float& X, float& Y) const
{
	const FSlateVec P = FSlateApplication::Get().Pointer;
	X = (float)P.X;
	Y = (float)P.Y;
	return P.X >= 0 && P.Y >= 0 && P.X < StageWindow.W && P.Y < StageWindow.H;
}
bool APlayerController::GetMousePosition(double& X, double& Y) const
{
	float A, B;
	const bool bIn = GetMousePosition(A, B);
	X = A;
	Y = B;
	return bIn;
}
void APlayerController::GetViewportSize(int32& X, int32& Y) const
{
	X = StageWindow.W;
	Y = StageWindow.H;
}
static bool Has(const std::vector<FKey>& In, const FKey& K) { return std::find(In.begin(), In.end(), K) != In.end(); }
bool APlayerController::IsInputKeyDown(const FKey& K) const { return Has(Down, K); }
bool APlayerController::WasInputKeyJustPressed(const FKey& K) const { return Has(Fresh, K); }
bool APlayerController::WasInputKeyJustReleased(const FKey& K) const { return Has(Let, K); }
UGameViewportClient* UWorld::GetGameViewport() const { return GEngine->GameViewport; }
// (each point in the turn of the world nearest the eye, as TheaterSpeed.cpp counts it)
static double EyeEast = 0, WorldWide = 0;
static FVector TurnedFor(const FVector& Of, const FVector& At) { return WorldWide > 0 ? At + FVector(0, std::round((EyeEast - Of.Y) / WorldWide) * WorldWide, 0) : At; }
void TheaterSpeed::RoundWorld(double EyeAlong, double Span)
{
	EyeEast = EyeAlong;
	WorldWide = Span;
}
TheaterSpeed::FEye::FEye(const APlayerController* InPlayer) : Player(InPlayer) {}
bool TheaterSpeed::FEye::ProjectSeen(const FVector& Seen, FVector2D& Out) const { return Player && Player->ProjectWorldLocationToScreen(Seen, Out); }
bool TheaterSpeed::FEye::Project(const FVector& At, FVector2D& Out) const { return ProjectSeen(TurnedFor(At, At), Out); }
bool TheaterSpeed::FEye::ProjectWith(const FVector& Middle, const FVector& At, FVector2D& Out) const { return ProjectSeen(TurnedFor(Middle, At), Out); }

// ---- pictures from files ----
static bool ReadPng(FILE* F, FImage& Out)
{
	png_image I = {};
	I.version = PNG_IMAGE_VERSION;
	if (!png_image_begin_read_from_stdio(&I, F)) return false;
	I.format = PNG_FORMAT_BGRA;
	Out.Init((int32)I.width, (int32)I.height, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	return png_image_finish_read(&I, nullptr, Out.RawData.GetData(), 0, nullptr) != 0;
}
/** (No reader of JPEG files stands on every machine: Python's Pillow, which the other drawing tools want too, reads them.) */
static bool ReadJpeg(const std::string& Name, FImage& Out)
{
	const std::string Ask = "python3 -c 'import sys; from PIL import Image; p = Image.open(sys.argv[1]).convert(\"RGBA\"); r, g, b, a = p.split(); sys.stdout.buffer.write(p.width.to_bytes(4, \"little\") + p.height.to_bytes(4, "
							"\"little\") + Image.merge(\"RGBA\", (b, g, r, a)).tobytes())' '" +
		Name + "'";
	FILE* F = popen(Ask.c_str(), "r");
	if (!F) return false;
	int32 Big[2] = {0, 0};
	bool bGood = std::fread(Big, 4, 2, F) == 2;
	if (bGood)
	{
		Out.Init(Big[0], Big[1], ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		bGood = std::fread(Out.RawData.GetData(), 1, (size_t)Out.RawData.Num(), F) == (size_t)Out.RawData.Num();
	}
	pclose(F);
	return bGood;
}
bool FImageUtils::LoadImage(const TCHAR* File, FImage& Out)
{
	const std::string Name(TCHAR_TO_UTF8(File));
	FILE* F = std::fopen(Name.c_str(), "rb");
	if (!F)
	{
		std::fprintf(stderr, "no picture %s\n", Name.c_str());
		return false;
	}
	uint8 Head[4] = {};
	const size_t N = std::fread(Head, 1, 4, F);
	std::rewind(F);
	const bool bGood = N == 4 && Head[0] == 0x89 && Head[1] == 'P' ? ReadPng(F, Out) : N == 4 && Head[0] == 0xFF && Head[1] == 0xD8 && ReadJpeg(Name, Out);
	std::fclose(F);
	return bGood;
}
UTexture2D* FImageUtils::CreateTexture2DFromImage(const FImage& From)
{
	UTexture2D* T = UTexture2D::CreateTransient(From.SizeX, From.SizeY, From.Format == ERawImageFormat::G8 ? PF_G8 : PF_B8G8R8A8);
	memcpy(T->Data->Mips[0].BulkData.Lock(LOCK_READ_WRITE), From.RawData.GetData(), (size_t)From.RawData.Num());
	T->SRGB = From.GammaSpace == EGammaSpace::sRGB;
	return T;
}
UTexture2D* FImageUtils::ImportFileAsTexture2D(const FString& File)
{
	FImage I;
	return LoadImage(*File, I) ? CreateTexture2DFromImage(I) : nullptr;
}
bool FImageUtils::SaveImageByExtension(const TCHAR*, const FImageView&, int32) { return false; }
void FImage::CopyTo(FImage& Out, ERawImageFormat F, EGammaSpace G) const
{
	if (F == Format)
	{
		Out = *this;
		Out.GammaSpace = G;
		return;
	}
	Out.SizeX = SizeX;
	Out.SizeY = SizeY;
	Out.Format = F;
	Out.GammaSpace = G;
	const int32 N = SizeX * SizeY;
	if (Format == ERawImageFormat::BGRA8 && F == ERawImageFormat::G8)
	{
		Out.RawData.SetNum(N);
		for (int32 I = 0; I < N; ++I) Out.RawData[I] = (uint8)((RawData[I * 4 + 2] * 77 + RawData[I * 4 + 1] * 150 + RawData[I * 4] * 29) >> 8);
	}
	else if (Format == ERawImageFormat::G8 && F == ERawImageFormat::BGRA8)
	{
		Out.RawData.SetNum(N * 4);
		for (int32 I = 0; I < N * 4; ++I) Out.RawData[I] = I % 4 == 3 ? 255 : RawData[I / 4];
	}
	else Out.RawData.SetNumZeroed(N * 4);
}
void FImage::ChangeFormat(ERawImageFormat F, EGammaSpace G)
{
	FImage To;
	CopyTo(To, F, G);
	*this = To;
}
void UTexture2D::UpdateTextureRegions(int32 Level, uint32 N, const FUpdateTextureRegion2D* R, uint32 Pitch, uint32 Bpp, uint8* From, TFunction<void(uint8*, const FUpdateTextureRegion2D*)> Done)
{
	uint8* To = (uint8*)Data->Mips[Level].BulkData.Lock(LOCK_READ_WRITE);
	const size_t Wide = (size_t)Data->Mips[Level].SizeX * Bpp;
	for (uint32 K = 0; K < N; ++K)
		for (uint32 Y = 0; Y < R[K].Height; ++Y) memcpy(To + (R[K].DestY + Y) * Wide + R[K].DestX * Bpp, From + (size_t)(R[K].SrcY + Y) * Pitch + R[K].SrcX * Bpp, R[K].Width * Bpp);
	++Changes;
	if (Done) Done(From, R);
}

// ---- the table: where things lie on it, and nothing to be seen ----
bool ACampaignMapActor::BuildMap()
{
	FString Error;
	if (!Data.Load(Error))
	{
		UE_LOG(LogTemp, Error, TEXT("The campaign map could not be read: %s"), *Error);
		return false;
	}
	return true;
}
/** The small map: plain sea in the right shape, since the frame round it and all that stands beside it take their width from it. */
UTexture2D* ACampaignMapActor::GetMinimap()
{
	static UTexture2D* Sea = nullptr;
	if (!Sea)
	{
		FImage Plain;
		Plain.Init(GetData().bWorld ? 340 : 202, GetData().bWorld ? 187 : 232, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		for (int64 At = 0; At + 3 < Plain.RawData.Num(); At += 4)
		{
			Plain.RawData[At] = 74, Plain.RawData[At + 1] = 52, Plain.RawData[At + 2] = 22, Plain.RawData[At + 3] = 255;
		}
		Sea = FImageUtils::CreateTexture2DFromImage(Plain);
	}
	return Sea;
}
FVector ACampaignMapActor::SurfacePoint(double X, double Y, double Lift) const { return MapToWorld(X, Y, Lift); }
FVector ACampaignMapActor::SurfacePointOver(double X, double Y, double Lift) const { return MapToWorld(X, Y, Lift); }
FVector ACampaignMapActor::SurfacePointKept(double X, double Y, double Lift) const { return MapToWorld(X, Y, Lift); }
// (The province he picked is kept, as on the real table: without it every order given in a province, on TROOPS and BUILD, went nowhere here.)
void ACampaignMapActor::SetSelectedRegion(int32 RegionId) { SelectedRegion = RegionId; }
void ACampaignMapActor::SetHoveredRegion(int32 RegionId) { HoveredRegion = RegionId; }
int32 ACampaignMapActor::RegionAtWorld(const FVector& World) const
{
	if (!Data.IsLoaded()) return INDEX_NONE;
	const FVector2D P = WorldToMap(World);
	return Data.FindRegionAt(P.X, P.Y);
}
