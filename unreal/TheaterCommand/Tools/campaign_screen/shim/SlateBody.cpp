// How the stand-in's widgets measure, place and draw themselves (Slate.h).
#include "Slate.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <unordered_map>
TSharedRef<SWidget> SNullWidget::NullWidget = []() -> TSharedRef<SWidget> {
	struct SNone : SLeafWidget
	{
		FVector2D ComputeDesiredSize(float) const override { return FVector2D(0, 0); }
		int32 OnPaint(const FPaintArgs&, const FGeometry&, const FSlateRect&, FSlateWindowElementList&, int32 Layer, const FWidgetStyle&, bool) const override { return Layer; }
	};
	TSharedRef<SNone> N = MakeShared<SNone>();
	N->Type = FName(TEXT("SNullWidgetContent"));
	N->Vis = EVisibility::SelfHitTestInvisible;
	return N;
}();
FNoChildren FNoChildren::NoChildrenInstance;
FFontOutlineSettings FFontOutlineSettings::NoOutline;
TSharedRef<SWidget> IToolTip::AsWidget() { return SNullWidget::NullWidget; }
#define ONE_KEY(K) const FKey EKeys::K = FKey(TEXT(#K));
THE_KEYS(ONE_KEY)
#undef ONE_KEY
const FKey EKeys::Invalid;
void EKeys::GetAllKeys(TArray<FKey>& O)
{
#define ONE_KEY(K) O.Add(EKeys::K);
	THE_KEYS(ONE_KEY)
#undef ONE_KEY
}
// ---- the lettering ----
namespace
{
	FT_Library Lib()
	{
		static FT_Library L = [] { FT_Library A; FT_Init_FreeType(&A); return A; }();
		return L;
	}
	FT_Face FaceOf(const FString& File)
	{
		static std::map<std::string, FT_Face> Kept;
		const std::string N = NarrowOf(File);
		auto I = Kept.find(N);
		if (I != Kept.end()) return I->second;
		FT_Face F = nullptr;
		if (FT_New_Face(Lib(), N.c_str(), 0, &F)) F = nullptr;
		if (!F) SayLog("LogSlate", ELogVerbosity::Warning, FString::Printf(TEXT("no such lettering: %s"), *File));
		return Kept[N] = F;
	}
	std::string FaceFile(const FSlateFontInfo& I)
	{
		if (!I.CompositeFont.IsValid()) return "";
		const auto& L = I.CompositeFont->DefaultTypeface.Fonts;
		for (const FTypefaceEntry& E : L)
			if (E.Name == I.TypefaceFontName) return NarrowOf(E.Font.File);
		return L.Num() ? NarrowOf(L[0].Font.File) : "";
	}
	std::string FallFile(const FSlateFontInfo& I)
	{
		if (!I.CompositeFont.IsValid()) return "";
		const auto& L = I.CompositeFont->FallbackTypeface.Typeface.Fonts;
		return L.Num() ? NarrowOf(L[0].Font.File) : "";
	}
	struct FSized
	{
		FT_Face F = nullptr, Fall = nullptr;
		int Px = 0;
		int Tall = 0, Base = 0;
		std::unordered_map<uint32, FGlyph*> Glyphs;
	};
}
int PixelsHigh(const FSlateFontInfo& I, float Scale) { return std::max(1, (int)std::lround(I.Size * 96.0 / 72.0 * Scale)); }
static FSized& SizedOf(const FSlateFontInfo& I, float Scale)
{
	static std::map<std::pair<std::string, int>, FSized> Kept;
	const std::string N = FaceFile(I);
	const int Px = PixelsHigh(I, Scale);
	FSized& S = Kept[{N, Px}];
	if (!S.Px)
	{
		S.Px = Px;
		S.F = N.empty() ? nullptr : FaceOf(FString(N));
		const std::string A = FallFile(I);
		if (!A.empty()) S.Fall = FaceOf(FString(A));
		if (S.F)
		{
			FT_Set_Pixel_Sizes(S.F, 0, Px);
			const auto Up = [&](int V) { return FT_MulFix(V, S.F->size->metrics.y_scale) / 64.0; };
			S.Tall = (int)std::lround(Up(S.F->height));
			S.Base = (int)std::lround(Up(S.F->descender));
		}
		else S.Tall = Px;
	}
	return S;
}
const FGlyph* GlyphOf(const FSlateFontInfo& I, float Scale, uint32 C)
{
	FSized& S = SizedOf(I, Scale);
	auto It = S.Glyphs.find(C);
	if (It != S.Glyphs.end()) return It->second;
	FGlyph* G = new FGlyph;
	FT_Face F = S.F;
	uint32 K = F ? FT_Get_Char_Index(F, C) : 0;
	if (!K && S.Fall)
	{
		K = FT_Get_Char_Index(S.Fall, C);
		if (K) F = S.Fall;
	}
	if (!K && C > 32) // (what no lettering of the game has, the engine takes from its own last one: signs like the small arrows)
	{
		static const FT_Face Last = FaceOf(TEXT("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"));
		K = Last ? FT_Get_Char_Index(Last, C) : 0;
		if (K) F = Last;
	}
	if (!K && C > 32) MissingSigns()[C]++;
	if (F)
	{
		FT_Set_Pixel_Sizes(F, 0, S.Px);
		if (!FT_Load_Glyph(F, K, FT_LOAD_DEFAULT) && !FT_Render_Glyph(F->glyph, FT_RENDER_MODE_NORMAL))
		{
			FT_GlyphSlot L = F->glyph;
			G->Advance = (float)(L->advance.x / 64);
			G->Left = L->bitmap_left;
			G->Top = L->bitmap_top;
			G->W = L->bitmap.width;
			G->H = L->bitmap.rows;
			G->Ink.resize(G->W * G->H);
			for (int Y = 0; Y < G->H; ++Y) memcpy(G->Ink.data() + Y * G->W, L->bitmap.buffer + Y * L->bitmap.pitch, G->W);
		}
		G->Index = K;
		G->Face = F;
	}
	return S.Glyphs[C] = G;
}
float KernOf(const FSlateFontInfo& I, float Scale, const FGlyph* A, const FGlyph* B)
{
	if (!A || !B || !A->Face || A->Face != B->Face || !FT_HAS_KERNING((FT_Face)A->Face)) return 0;
	FT_Vector V;
	FT_Set_Pixel_Sizes((FT_Face)A->Face, 0, PixelsHigh(I, Scale));
	FT_Get_Kerning((FT_Face)A->Face, A->Index, B->Index, FT_KERNING_DEFAULT, &V);
	return (float)(V.x / 64);
}
std::map<uint32, int>& MissingSigns()
{
	static std::map<uint32, int> M;
	return M;
}
/** (Read off the MacBook Air's own pictures of 25 December 2026, a window of 2880 by 1756: 120 at size 14 is two points there, 220 at size 9 is two.) */
float SpacingOf(const FSlateFontInfo& I, float Scale) { return (float)(int)(I.LetterSpacing * I.Size * Scale / 1000.0); }
int BaselineOf(const FSlateFontInfo& I, float Scale)
{
	FSized& S = SizedOf(I, Scale);
	return S.Tall + S.Base;
}
FSlateVec FSlateFontMeasure::Measure(const FString& T, const FSlateFontInfo& F, float Scale) const
{
	float X = 0, Most = 0;
	int Lines = 1;
	const float Gap = SpacingOf(F, Scale);
	const FGlyph* Was = nullptr;
	for (int32 I = 0; I < T.Len(); ++I)
	{
		const uint32 C = T[I];
		if (C == '\n')
		{
			Most = std::max(Most, X);
			X = 0;
			++Lines;
			Was = nullptr;
			continue;
		}
		const FGlyph* G = GlyphOf(F, Scale, C);
		X += G->Advance + Gap + KernOf(F, Scale, Was, G);
		Was = G;
	}
	return {std::max(Most, X), (float)(Lines * SizedOf(F, Scale).Tall)};
}
uint16 FSlateFontMeasure::GetMaxCharacterHeight(const FSlateFontInfo& F, float Scale) const { return (uint16)SizedOf(F, Scale).Tall; }
int16 FSlateFontMeasure::GetBaseline(const FSlateFontInfo& F, float Scale) const { return (int16)SizedOf(F, Scale).Base; }
TSharedRef<FSlateFontMeasure> FSlateRenderer::GetFontMeasureService() const
{
	static TSharedRef<FSlateFontMeasure> M = MakeShared<FSlateFontMeasure>();
	return M;
}
FLaidText LayWords(const std::vector<FWordPiece>& Pieces, float WrapAt, float Scale, float LinePct, ETextWrappingPolicy How)
{
	static const FSlateFontMeasure M;
	FLaidText Out;
	FLaidLine Line;
	const float Room = WrapAt > 0 ? WrapAt * Scale : 0;
	float LastTall = Pieces.empty() ? 0 : M.GetMaxCharacterHeight(Pieces[0].Font, Scale);
	auto End = [&] {
		// (a space that ends a line takes no room there)
		float W = 0;
		for (size_t I = 0; I < Line.Words.size(); ++I)
		{
			FLaidWord& E = Line.Words[I];
			float Wide = E.W;
			if (I + 1 == Line.Words.size() && Out.Lines.size() + 1 && Room > 0)
			{
				FString T = E.Words.TrimEnd();
				if (T.Len() != E.Words.Len()) Wide = M.Measure(T, Pieces[E.Piece].Font, Scale).X;
			}
			W = std::max(W, E.X + Wide);
			Line.H = std::max(Line.H, (float)M.GetMaxCharacterHeight(Pieces[E.Piece].Font, Scale));
		}
		if (Line.Words.empty()) Line.H = LastTall;
		LastTall = Line.H;
		Line.W = W;
		Line.Y = Out.Size.Y;
		Out.Size.Y += Line.H * LinePct;
		Out.Size.X = std::max(Out.Size.X, W);
		Out.Lines.push_back(Line);
		Line = FLaidLine();
	};
	float X = 0;
	auto Put = [&](int P, const FString& T, float W) {
		if (!Line.Words.empty() && Line.Words.back().Piece == P)
		{
			Line.Words.back().Words += T;
			Line.Words.back().W += W;
		}
		else Line.Words.push_back({P, T, X, W});
		X += W;
	};
	for (int P = 0; P < (int)Pieces.size(); ++P)
	{
		const FString& S = Pieces[P].Words;
		int32 I = 0;
		while (I < S.Len())
		{
			if (S[I] == '\n' || S[I] == '\r')
			{
				if (S[I] == '\n')
				{
					End();
					X = 0;
				}
				++I;
				continue;
			}
			int32 J = I;
			while (J < S.Len() && S[J] != '\n' && S[J] != '\r')
			{
				const TCHAR C = S[J++];
				const TCHAR N = J < S.Len() ? S[J] : 0;
				if (C == ' ' && N != ' ') break;
				if ((C == '-' || C == 0x2013 || C == 0x2014 || C == '/') && N && N != ' ' && !FChar::IsDigit(N) && J - I > 1) break;
			}
			const FString T = S.Mid(I, J - I);
			const float Full = M.Measure(T, Pieces[P].Font, Scale).X;
			const float Bare = Room > 0 ? M.Measure(T.TrimEnd(), Pieces[P].Font, Scale).X : Full;
			if (Room > 0 && X > 0 && X + Bare > Room + 0.01f)
			{
				End();
				X = 0;
			}
			if (Room > 0 && Bare > Room && How == ETextWrappingPolicy::AllowPerCharacterWrapping)
			{
				for (int32 K = 0; K < T.Len(); ++K)
				{
					const FString One = T.Mid(K, 1);
					const float W = M.Measure(One, Pieces[P].Font, Scale).X;
					if (X > 0 && X + W > Room)
					{
						End();
						X = 0;
					}
					Put(P, One, W);
				}
			}
			else Put(P, T, Full);
			I = J;
		}
	}
	End();
	return Out;
}
// ---- every widget ----
void SWidget::SlatePrepass(float Scale)
{
	LastScale = Scale;
	bUnmeasured = false;
	if (bHasCustomPrepass || bHasRelativeLayoutScale) CustomPrepass(Scale);
	if (FChildren* C = GetChildren())
	{
		for (int32 I = 0; I < C->Num(); ++I)
		{
			TSharedRef<SWidget> Each = C->GetChildAt(I);
			if (Each->GetVisibility() != EVisibility::Collapsed) Each->SlatePrepass(Scale * (bHasRelativeLayoutScale ? GetRelativeLayoutScale(I, Scale) : 1.0f));
		}
	}
	Desired = FSlateVec(ComputeDesiredSize(Scale));
}
FArrangedWidget SWidget::Lay(const FGeometry& G, const TSharedRef<SWidget>& C, const FSlateVec& At, const FSlateVec& Size, float S) const
{
	const TOptional<FSlateRenderTransform> T = C->Turn.Get();
	const FSlateLayoutTransform L(S, At);
	return FArrangedWidget(C, T.IsSet() ? G.MakeChild(Size, L, T.GetValue(), FSlateVec(C->Pivot.Get())) : G.MakeChild(Size, L));
}
bool SWidget::IsChildWidgetCulled(const FSlateRect& Cull, const FArrangedWidget& C) const
{
	if (C.Widget->Clip == EWidgetClipping::ClipToBoundsAlways && !Cull.IsValid()) return true;
	return !FSlateRect::DoRectanglesIntersect(Cull, C.Geometry.GetRenderBoundingRect());
}
int32 SWidget::Paint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	SWidget* Me = const_cast<SWidget*>(this);
	Placed = G;
	PaintedAt = GFrameCounter;
	PaintLayer = Layer;
	if (bTicks && Args.bTicks) Me->Tick(G, Args.Time, Args.Delta);
	FWidgetStyle Mine(Style);
	Mine.BlendOpacity(Opacity);
	PaintAlpha = Mine.Tint.A;
	const FSlateRect Bounds = G.GetRenderBoundingRect();
	const bool bCut = Clip == EWidgetClipping::ClipToBounds || Clip == EWidgetClipping::ClipToBoundsAlways || Clip == EWidgetClipping::ClipToBoundsWithoutIntersecting
		|| (Clip == EWidgetClipping::OnDemand && (Desired.X > G.Size.X + 0.5f || Desired.Y > G.Size.Y + 0.5f));
	FSlateRect Within = bCut ? (Clip == EWidgetClipping::ClipToBoundsWithoutIntersecting ? Bounds : Cull.IntersectionWith(Bounds)) : Cull;
	if (bCut) Out.PushClip(FSlateClippingZone(Bounds));
	PaintClip = Out.Clips.empty() ? Cull : Out.Clips.back();
	const SWidget* Was = Out.Now;
	Out.Now = this;
	const int32 Last = OnPaint(Args, G, Within, Out, Layer, Mine, bParentEnabled);
	Out.Now = Was;
	if (bCut) Out.PopClip();
	return Last;
}
static void FindIn(const SWidget& W, const FGeometry& G, const TSet<TSharedRef<SWidget>>& Find, TMap<TSharedRef<SWidget>, FArrangedWidget>& Found)
{
	FArrangedChildren C(EVisibility::Visible);
	W.ArrangeChildren(G, C);
	for (const FArrangedWidget& E : C)
	{
		if (Find.Contains(E.Widget)) Found.Add(E.Widget, E);
		FindIn(E.Widget.Get(), E.Geometry, Find, Found);
	}
}
bool SWidget::FindChildGeometries(const FGeometry& G, const TSet<TSharedRef<SWidget>>& Find, TMap<TSharedRef<SWidget>, FArrangedWidget>& Found) const
{
	FindIn(*this, G, Find, Found);
	return Found.Num() == Find.Num();
}
FGeometry SWidget::FindChildGeometry(const FGeometry& G, TSharedRef<SWidget> W) const
{
	TSet<TSharedRef<SWidget>> F;
	F.Add(W);
	TMap<TSharedRef<SWidget>, FArrangedWidget> R;
	FindIn(*this, G, F, R);
	const FArrangedWidget* A = R.Find(W);
	return A ? A->Geometry : FGeometry();
}
FArrangedWithin AlignWithin(int Align, float Room, float Wanted, float Before, float After, bool bClamp)
{
	if (Align == 0) return {Before, std::max(Room - Before - After, 0.0f)};
	const float Size = std::max(bClamp ? std::min(Wanted, Room - Before - After) : Wanted, 0.0f);
	if (Align == 1) return {Before, Size};
	if (Align == 2) return {(Room - Size) / 2 + Before - After, Size};
	return {Room - Size - After, Size};
}
static bool Counts(const TSharedPtr<SWidget>& W) { return W.IsValid() && W->GetVisibility() != EVisibility::Collapsed; }
// ---- panels ----
int32 SPanel::PaintArrangedChildren(const FPaintArgs& Args, const FArrangedChildren& C, const FGeometry&, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	int32 Most = Layer;
	const FPaintArgs Mine = Args.WithNewParent(this);
	const bool bOn = ShouldBeEnabled(bParentEnabled);
	for (const FArrangedWidget& E : C)
		if (!IsChildWidgetCulled(Cull, E)) Most = std::max(Most, E.Widget->Paint(Mine, E.Geometry, Cull, Out, Layer, Style, bOn));
	return Most;
}
int32 SPanel::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	FArrangedChildren C(EVisibility::Visible);
	ArrangeChildren(G, C);
	return PaintArrangedChildren(Args, C, G, Cull, Out, Layer, Style, bParentEnabled);
}
FVector2D SCompoundWidget::ComputeDesiredSize(float) const
{
	if (!Counts(ChildSlot.W)) return FVector2D(0, 0);
	return FVector2D(ChildSlot.W->GetDesiredSize() + ChildSlot.Pad.Get().GetDesiredSize());
}
static void LayOne(const SWidget& Me, const FGeometry& G, const FSlotBase& S, FArrangedChildren& C)
{
	if (!S.W.IsValid()) return;
	const EVisibility V = S.W->GetVisibility();
	if (!C.Accepts(V)) return;
	const FMargin P = S.Pad.Get();
	const FSlateVec D = S.W->GetDesiredSize();
	const FArrangedWithin X = AlignWithin(S.H, G.Size.X, D.X, P.Left, P.Right), Y = AlignWithin(S.V, G.Size.Y, D.Y, P.Top, P.Bottom);
	C.AddWidget(Me.Lay(G, S.W.ToSharedRef(), {X.Offset, Y.Offset}, {X.Size, Y.Size}));
}
void SCompoundWidget::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const { LayOne(*this, G, ChildSlot, C); }
int32 SCompoundWidget::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	FArrangedChildren C(EVisibility::Visible);
	ArrangeChildren(G, C);
	if (C.Num() == 0) return Layer;
	const FArrangedWidget& E = C[0];
	if (IsChildWidgetCulled(Cull, E)) return Layer;
	FWidgetStyle S(Style);
	S.BlendColorAndOpacityTint(InkOver.Get()).SetForegroundColor(Foreground.Get());
	return E.Widget->Paint(Args.WithNewParent(this), E.Geometry, Cull, Out, Layer + 1, S, ShouldBeEnabled(bParentEnabled));
}
FVector2D SBoxPanel::ComputeDesiredSize(float) const
{
	double Along = 0, Across = 0;
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		const FMargin P = S->Pad.Get();
		const FSlateVec D = S->W->GetDesiredSize();
		const double A = bAcross ? D.X : D.Y, B = bAcross ? D.Y + P.Down() : D.X + P.Across();
		double Mine = A;
		if (S->Least.IsSet() && S->Least.Get() > 0) Mine = std::max(Mine, (double)S->Least.Get());
		if (S->Most.IsSet() && S->Most.Get() > 0) Mine = std::min(Mine, (double)S->Most.Get());
		Along += Mine + (bAcross ? P.Across() : P.Down());
		Across = std::max(Across, B);
	}
	return bAcross ? FVector2D(Along, Across) : FVector2D(Across, Along);
}
void SBoxPanel::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	float Total = 0, Fixed = 0;
	bool bAny = false;
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		bAny = true;
		const FMargin P = S->Pad.Get();
		Fixed += bAcross ? P.Across() : P.Down();
		if (S->Rule == FSlotBase::Fill) Total += S->Share.Get();
		else
		{
			const FSlateVec D = S->W->GetDesiredSize();
			float A = bAcross ? D.X : D.Y;
			if (S->Least.IsSet() && S->Least.Get() > 0) A = std::max(A, S->Least.Get());
			if (S->Most.IsSet() && S->Most.Get() > 0) A = std::min(A, S->Most.Get());
			Fixed += A;
		}
	}
	if (!bAny) return;
	const float Free = std::max(0.0f, (bAcross ? G.Size.X : G.Size.Y) - Fixed);
	float At = 0;
	for (const auto& S : Children.L)
	{
		if (!S->W.IsValid()) continue;
		const EVisibility V = S->W->GetVisibility();
		const FSlateVec D = S->W->GetDesiredSize();
		float Size = 0;
		if (V != EVisibility::Collapsed)
		{
			if (S->Rule == FSlotBase::Fill) Size = Total > 0 ? Free * S->Share.Get() / Total : 0;
			else Size = bAcross ? D.X : D.Y;
			if (S->Least.IsSet() && S->Least.Get() > 0) Size = std::max(Size, S->Least.Get());
			if (S->Most.IsSet() && S->Most.Get() > 0) Size = std::min(Size, S->Most.Get());
		}
		const FMargin P = S->Pad.Get();
		const FArrangedWithin X = AlignWithin(S->H, bAcross ? Size + P.Across() : G.Size.X, D.X, P.Left, P.Right);
		const FArrangedWithin Y = AlignWithin(S->V, bAcross ? G.Size.Y : Size + P.Down(), D.Y, P.Top, P.Bottom);
		const FSlateVec Where = bAcross ? FSlateVec(At + X.Offset, Y.Offset) : FSlateVec(X.Offset, At + Y.Offset);
		if (C.Accepts(V)) C.AddWidget(Lay(G, S->W.ToSharedRef(), Where, {X.Size, Y.Size}));
		if (V != EVisibility::Collapsed) At += Size + (bAcross ? P.Across() : P.Down());
	}
}
FVector2D SOverlay::ComputeDesiredSize(float) const
{
	FVector2D M(0, 0);
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		const FVector2D D(S->W->GetDesiredSize() + S->Pad.Get().GetDesiredSize());
		M.X = std::max(M.X, D.X);
		M.Y = std::max(M.Y, D.Y);
	}
	return M;
}
void SOverlay::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	for (const auto& S : Children.L) LayOne(*this, G, *S, C);
}
int32 SOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	FArrangedChildren C(EVisibility::Visible);
	ArrangeChildren(G, C);
	int32 Most = Layer;
	const FPaintArgs Mine = Args.WithNewParent(this);
	const bool bOn = ShouldBeEnabled(bParentEnabled);
	for (int32 I = 0; I < C.Num(); ++I)
	{
		if (IsChildWidgetCulled(Cull, C[I])) continue;
		if (I > 0) ++Most;
		const int32 Drawn = C[I].Widget->Paint(Mine, C[I].Geometry, Cull, Out, Most, Style, bOn);
		Most = Drawn + std::min(std::max((Drawn - Most) / 10, 1) * 10, 100);
	}
	return Most;
}
void SCanvas::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	for (const auto& S : Children.L)
	{
		if (!S->W.IsValid() || !C.Accepts(S->W->GetVisibility())) continue;
		const FVector2D Big = S->Big.Get(), At = S->At.Get();
		const FVector2D O(S->H == HAlign_Center ? -Big.X / 2 : S->H == HAlign_Right ? -Big.X : 0, S->V == VAlign_Center ? -Big.Y / 2 : S->V == VAlign_Bottom ? -Big.Y : 0);
		C.AddWidget(Lay(G, S->W.ToSharedRef(), FSlateVec(At + O), FSlateVec(Big)));
	}
}
void SWrapBox::Construct(const FArguments& A)
{
	Wide = A._PreferredWidth.IsSet() ? A._PreferredWidth : A._PreferredSize;
	Inner = A._InnerSlotPadding;
	bOwnWidth = A._UseAllottedSize || A._UseAllottedWidth;
	bTicks = bOwnWidth;
	HA = A._HAlign;
	Take(A._Slots);
}
void SWrapBox::Tick(const FGeometry& G, const double, const float)
{
	if (bOwnWidth && Wide.Get() != G.Size.X)
	{
		Wide = G.Size.X;
		bUnmeasured = true;
	}
}
std::vector<SWrapBox::FPlaced> SWrapBox::Place(float Width, FSlateVec& Whole) const
{
	std::vector<FPlaced> Out;
	size_t LineFrom = 0;
	float X = 0, Y = 0, Tall = 0, MostX = 0;
	auto End = [&] {
		for (size_t I = LineFrom; I < Out.size(); ++I)
		{
			FPlaced& E = Out[I];
			if (E.S->bFillRest && I + 1 == Out.size()) E.Size.X = std::max(E.Size.X, Width - E.At.X);
			const FArrangedWithin V = AlignWithin(E.S->V, Tall, E.Size.Y, 0, 0);
			E.At.Y = Y + V.Offset;
			E.Size.Y = V.Size;
		}
		const float Slack = Width - X;
		if (HA == HAlign_Center || HA == HAlign_Right)
			for (size_t I = LineFrom; I < Out.size(); ++I) Out[I].At.X += HA == HAlign_Center ? Slack / 2 : Slack;
		MostX = std::max(MostX, X);
		Y += Tall;
		LineFrom = Out.size();
		X = Tall = 0;
	};
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		const FMargin P = S->Pad.Get();
		const FSlateVec D = S->W->GetDesiredSize() + P.GetDesiredSize();
		if (LineFrom < Out.size())
		{
			if (X + Inner.X + D.X > Width + 0.01f)
			{
				End();
				Y += (float)Inner.Y;
			}
			else X += (float)Inner.X;
		}
		Out.push_back({S.get(), {X, Y}, D});
		X += D.X;
		Tall = std::max(Tall, D.Y);
	}
	if (LineFrom < Out.size()) End();
	Whole = {MostX, Y};
	return Out;
}
FVector2D SWrapBox::ComputeDesiredSize(float) const
{
	FSlateVec W;
	Place(Wide.Get(), W);
	return FVector2D(W);
}
void SWrapBox::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	FSlateVec Whole;
	for (const FPlaced& E : Place(bOwnWidth ? G.Size.X : Wide.Get(), Whole))
	{
		const FMargin P = E.S->Pad.Get();
		if (C.Accepts(E.S->W->GetVisibility())) C.AddWidget(Lay(G, E.S->W.ToSharedRef(), {E.At.X + P.Left, E.At.Y + P.Top}, {E.Size.X - P.Across(), E.Size.Y - P.Down()}));
	}
}
void SBox::Construct(const FArguments& A)
{
	W = A._WidthOverride;
	H = A._HeightOverride;
	MinW = A._MinDesiredWidth;
	MinH = A._MinDesiredHeight;
	MaxW = A._MaxDesiredWidth;
	MaxH = A._MaxDesiredHeight;
	ChildSlot.HAlign(A._HAlign).VAlign(A._VAlign).Padding(A._Padding)[A._Content.Widget];
}
FVector2D SBox::ComputeDesiredSize(float) const
{
	if (!Counts(ChildSlot.W)) return FVector2D(0, 0);
	const FSlateVec D = ChildSlot.W->GetDesiredSize() + ChildSlot.Pad.Get().GetDesiredSize();
	auto One = [](const TAttribute<FOptionalSize>& Is, const TAttribute<FOptionalSize>& Min, const TAttribute<FOptionalSize>& Max, float V) {
		const FOptionalSize A = Is.Get();
		if (A.IsSet()) return A.Get();
		const FOptionalSize L = Min.Get(), M = Max.Get();
		if (L.IsSet()) V = std::max(V, L.Get());
		if (M.IsSet()) V = std::min(V, M.Get());
		return V;
	};
	return FVector2D(One(W, MinW, MaxW, D.X), One(H, MinH, MaxH, D.Y));
}
void SBox::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const { LayOne(*this, G, ChildSlot, C); }
void SImage::Construct(const FArguments& A)
{
	Pic = A._Image;
	Ink = A._ColorAndOpacity;
	Big = A._DesiredSizeOverride;
	bTicks = false;
	if (A._OnMouseButtonDown.IsBound()) Down = [D = A._OnMouseButtonDown](const FGeometry& G, const FPointerEvent& E) { return D.Execute(G, E); };
}
FVector2D SImage::ComputeDesiredSize(float) const
{
	const TOptional<FVector2D> O = Big.Get();
	if (O.IsSet()) return O.GetValue();
	const FSlateBrush* B = Pic.Get();
	return B ? FVector2D(B->ImageSize) : FVector2D(0, 0);
}
int32 SImage::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FSlateBrush* B = Pic.Get();
	if (B && B->DrawAs != ESlateBrushDrawType::NoDrawType)
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), B, ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect, Style.Tint * Ink.Get().GetColor(Style) * B->GetTint(Style));
	return Layer;
}
void SBorder::Construct(const FArguments& A)
{
	ChildSlot.HAlign(A._HAlign).VAlign(A._VAlign).Padding(A._Padding)[A._Content.Widget];
	Image = A._BorderImage;
	Behind = A._BorderBackgroundColor;
	InkOver = A._ColorAndOpacity;
	Foreground = A._ForegroundColor;
	auto Take = [](const FPointerDelegate& D) -> FPress {
		if (!D.IsBound()) return nullptr;
		return [D](const FGeometry& G, const FPointerEvent& E) { return D.Execute(G, E); };
	};
	Down = Take(A._OnMouseButtonDown);
	Up = Take(A._OnMouseButtonUp);
	Move = Take(A._OnMouseMove);
	Twice = Take(A._OnMouseDoubleClick);
}
void SBorder::SetOnMouseButtonDown(const FPointerDelegate& D) { Down = [D](const FGeometry& G, const FPointerEvent& E) { return D.Execute(G, E); }; }
int32 SBorder::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FSlateBrush* B = Image.Get();
	if (B && B->DrawAs != ESlateBrushDrawType::NoDrawType)
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), B, ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect, B->GetTint(Style) * Style.Tint * Behind.Get().GetColor(Style));
	return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer, Style, bParentEnabled);
}
void SButton::Construct(const FArguments& A)
{
	Style = A._ButtonStyle ? A._ButtonStyle : &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>(TEXT("Button"));
	Content = A._ContentPadding;
	TSharedRef<SWidget> Inside = A._Content.Widget;
	if (A._Text.IsSet()) Inside = SNew(STextBlock).Text(A._Text);
	ChildSlot.HAlign(A._HAlign).VAlign(A._VAlign).Padding(TAttribute<FMargin>::CreateLambda([this]() { return Content.Get() + (bPress ? Style->PressedPadding : Style->NormalPadding); }))[Inside];
	Behind = A._ButtonColorAndOpacity;
	Foreground = A._ForegroundColor;
	Click = A._OnClicked;
	Hover = A._OnHovered;
	Unhover = A._OnUnhovered;
}
const FSlateBrush* SButton::GetBorder() const { return !IsEnabled() ? &Style->Disabled : bPress ? &Style->Pressed : bOver ? &Style->Hovered : &Style->Normal; }
void SButton::SimulateClick()
{
	if (Click.IsBound()) Click.Execute();
}
FReply SButton::OnMouseButtonDown(const FGeometry&, const FPointerEvent& E)
{
	if (!IsEnabled() || E.Button != EKeys::LeftMouseButton) return FReply::Unhandled();
	bPress = true;
	return FReply::Handled().CaptureMouse(AsShared());
}
FReply SButton::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E)
{
	const bool bWas = bPress;
	bPress = false;
	if (!IsEnabled() || E.Button != EKeys::LeftMouseButton || !bWas) return FReply::Unhandled();
	if (G.IsUnderLocation(E.At) && Click.IsBound()) return Click.Execute();
	return FReply::Handled();
}
void SButton::OnMouseEnter(const FGeometry&, const FPointerEvent&)
{
	bOver = true;
	if (Hover.IsBound()) Hover.Execute();
}
void SButton::OnMouseLeave(const FPointerEvent&)
{
	bOver = false;
	if (Unhover.IsBound()) Unhover.Execute();
}
int32 SButton::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Look, bool bParentEnabled) const
{
	const FSlateBrush* B = GetBorder();
	const bool bOn = ShouldBeEnabled(bParentEnabled);
	if (B->DrawAs != ESlateBrushDrawType::NoDrawType)
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), B, bOn ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect, B->GetTint(Look) * Look.Tint * Behind.Get().GetColor(Look));
	return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer, Look, bParentEnabled);
}
// ---- words ----
const FTextBlockStyle& FTextBlockStyle::GetDefault()
{
	static FTextBlockStyle S = [] {
		FTextBlockStyle A;
		A.Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10);
		A.ColorAndOpacity = FSlateColor::UseForeground();
		return A;
	}();
	return S;
}
void STextBlock::Construct(const FArguments& A)
{
	Style = A._TextStyle ? *A._TextStyle : FTextBlockStyle::GetDefault();
	Words = A._Text;
	Face = A._Font;
	Ink = A._ColorAndOpacity;
	Shadow = A._ShadowOffset;
	ShadowInk = A._ShadowColorAndOpacity;
	Edge = A._Margin;
	if (A._LineHeightPercentage.IsSet()) LinePct = A._LineHeightPercentage;
	if (A._Justification.IsSet()) Just = A._Justification;
	if (A._WrappingPolicy.IsSet()) How = A._WrappingPolicy;
	MinW = A._MinDesiredWidth;
	WrapTextAt.A = A._WrapTextAt;
	AutoWrapText.A = A._AutoWrapText;
}
float STextBlock::FoldAt() const
{
	float W = WrapTextAt.Get();
	if (AutoWrapText.Get() && Stood.X > 0) W = W > 0 ? std::min(W, Stood.X) : Stood.X;
	return std::max(0.0f, W);
}
std::vector<FWordPiece> STextBlock::Pieces() const
{
	FWordPiece P;
	P.Words = Words.Get().ToString();
	P.Font = GetFont();
	P.Ink = Ink.IsSet() ? Ink.Get() : Style.ColorAndOpacity;
	P.Shadow = Shadow.IsSet() ? Shadow.Get() : Style.ShadowOffset;
	P.ShadowInk = ShadowInk.IsSet() ? ShadowInk.Get() : Style.ShadowColorAndOpacity;
	return {P};
}
FVector2D STextBlock::ComputeDesiredSize(float Scale) const
{
	const FMargin M = Edge.Get();
	const float Fold = FoldAt();
	Laid = LayWords(Pieces(), Fold > 0 ? std::max(1.0f, Fold - M.Across()) : 0, Scale, LinePct.Get(), How.Get());
	return FVector2D(std::max(Laid.Size.X / Scale + M.Across(), MinW.Get()), Laid.Size.Y / Scale + M.Down());
}
static int32 DrawWords(const std::vector<FWordPiece>& P, const FLaidText& L, ETextJustify::Type J, const FMargin& M, const FGeometry& G, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn)
{
	const ESlateDrawEffect E = bOn ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
	const float S = G.Scale;
	int32 Last = Layer;
	for (const FLaidLine& Line : L.Lines)
	{
		const float Slack = (G.Size.X - M.Across()) * S - Line.W;
		const float Shift = J == ETextJustify::Center ? std::floor(Slack / 2) : J == ETextJustify::Right || J == ETextJustify::InvariantRight ? Slack : 0;
		for (const FLaidWord& W : Line.Words)
		{
			const FWordPiece& Q = P[W.Piece];
			const FSlateVec At(M.Left + (Shift + W.X) / S, M.Top + (Line.Y + (Line.H - FSlateFontMeasure().GetMaxCharacterHeight(Q.Font, S))) / S), Size(W.W / S, Line.H / S);
			if (!(Q.Shadow.X == 0 && Q.Shadow.Y == 0) && Q.ShadowInk.A > 0)
				FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(At + FSlateVec(Q.Shadow))), W.Words, Q.Font, E, Style.Tint * Q.ShadowInk);
			Last = Layer + 1;
			FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(Size, FSlateLayoutTransform(At)), W.Words, Q.Font, E, Style.Tint * Q.Ink.GetColor(Style));
		}
	}
	return Last;
}
int32 STextBlock::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Look, bool bParentEnabled) const
{
	const std::vector<FWordPiece> P = Pieces();
	const FSlateVec Was = Laid.Size;
	Stood = G.Size;
	const FMargin M = Edge.Get();
	const float Fold = FoldAt();
	Laid = LayWords(P, Fold > 0 ? std::max(1.0f, Fold - M.Across()) : 0, G.Scale, LinePct.Get(), How.Get());
	if (Fold > 0 && !Laid.Size.Equals(Was, 0.5f)) const_cast<STextBlock*>(this)->bUnmeasured = true;
	return DrawWords(P, Laid, Just.Get(), M, G, Out, Layer, Look, ShouldBeEnabled(bParentEnabled));
}
void SRichTextBlock::Construct(const FArguments& A)
{
	Style = A._TextStyle ? *A._TextStyle : FTextBlockStyle::GetDefault();
	Words = A._Text;
	WrapAt = A._WrapTextAt;
	bFolds = A._AutoWrapText;
	LinePct = A._LineHeightPercentage;
	Just = A._Justification;
	Set = A._DecoratorStyleSet;
	bTicks = false;
}
float SRichTextBlock::FoldAt() const
{
	float W = WrapAt.Get();
	if (bFolds.Get() && Stood.X > 0) W = W > 0 ? std::min(W, Stood.X) : Stood.X;
	return std::max(0.0f, W);
}
std::vector<FWordPiece> SRichTextBlock::Pieces() const
{
	std::vector<FWordPiece> Out;
	const FString S = Words.Get().ToString();
	auto Add = [&](FString T, const FTextBlockStyle& Y) {
		if (T.IsEmpty()) return;
		T = T.Replace(TEXT("&lt;"), TEXT("<")).Replace(TEXT("&gt;"), TEXT(">")).Replace(TEXT("&quot;"), TEXT("\"")).Replace(TEXT("&amp;"), TEXT("&"));
		FWordPiece P;
		P.Words = T;
		P.Font = Y.Font;
		P.Ink = Y.ColorAndOpacity;
		P.Shadow = Y.ShadowOffset;
		P.ShadowInk = Y.ShadowColorAndOpacity;
		Out.push_back(P);
	};
	int32 At = 0;
	while (At < S.Len())
	{
		const int32 Open = S.Find(TEXT("<"), ESearchCase::CaseSensitive, ESearchDir::FromStart, At);
		if (Open == INDEX_NONE) break;
		const int32 Shut = S.Find(TEXT(">"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Open);
		const int32 End = Shut == INDEX_NONE ? INDEX_NONE : S.Find(TEXT("</>"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Shut);
		if (End == INDEX_NONE) break;
		Add(S.Mid(At, Open - At), Style);
		const FString Name = S.Mid(Open + 1, Shut - Open - 1);
		Add(S.Mid(Shut + 1, End - Shut - 1), Set && Set->HasWidgetStyle<FTextBlockStyle>(FName(*Name)) ? Set->GetWidgetStyle<FTextBlockStyle>(FName(*Name)) : Style);
		At = End + 3;
	}
	Add(S.Mid(At), Style);
	if (Out.empty())
	{
		FWordPiece P;
		P.Font = Style.Font;
		Out.push_back(P);
	}
	return Out;
}
FVector2D SRichTextBlock::ComputeDesiredSize(float Scale) const { return FVector2D(LayWords(Pieces(), FoldAt(), Scale, LinePct.IsSet() ? LinePct.Get() : 1, ETextWrappingPolicy::DefaultWrapping).Size / Scale); }
int32 SRichTextBlock::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Look, bool bParentEnabled) const
{
	Stood = G.Size;
	const std::vector<FWordPiece> P = Pieces();
	return DrawWords(P, LayWords(P, FoldAt(), G.Scale, LinePct.IsSet() ? LinePct.Get() : 1, ETextWrappingPolicy::DefaultWrapping), Just.Get(), FMargin(), G, Out, Layer, Look, ShouldBeEnabled(bParentEnabled));
}
// ---- the engine's own looks ----
FString PlainFace(const TCHAR* Weight);
TSharedRef<const FCompositeFont> FCoreStyle::GetDefaultFont()
{
	static TSharedRef<FStandaloneCompositeFont> F = [] {
		TSharedRef<FStandaloneCompositeFont> C = MakeShared<FStandaloneCompositeFont>();
		for (const TCHAR* W : {TEXT("Regular"), TEXT("Bold"), TEXT("Italic"), TEXT("Light"), TEXT("Mono")}) C->DefaultTypeface.AppendFont(FName(W), PlainFace(W));
		return C;
	}();
	return F;
}
FSlateFontInfo FCoreStyle::GetDefaultFontStyle(const FName& Face, float Size, const FFontOutlineSettings& O) { return FSlateFontInfo(TSharedPtr<const FCompositeFont>(GetDefaultFont()), Size, Face, O); }
const ISlateStyle& FCoreStyle::Get()
{
	static FSlateStyleSet* S = [] {
		FSlateStyleSet* A = new FSlateStyleSet(TEXT("CoreStyle"));
		A->Set(TEXT("GenericWhiteBox"), new FSlateColorBrush(FLinearColor(1, 1, 1, 1)));
		A->Set(TEXT("WhiteBrush"), new FSlateColorBrush(FLinearColor(1, 1, 1, 1)));
		A->Set(TEXT("NoBorder"), new FSlateNoResource());
		A->Set(TEXT("NoBrush"), new FSlateNoResource());
		A->Set(TEXT("ToolTip.Background"), new FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.02f, 0.02f, 1), 4.0f));
		A->Set(TEXT("Border"), new FSlateColorBrush(FLinearColor(0.1f, 0.1f, 0.1f, 1)));
		FButtonStyle B;
		B.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.04f, 0.04f, 0.04f, 1), 4.0f)).SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.08f, 0.08f, 0.08f, 1), 4.0f)).SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.02f, 0.02f, 1), 4.0f)).SetDisabled(B.Normal);
		A->Set(TEXT("Button"), B);
		FButtonStyle N;
		N.SetNormal(FSlateNoResource()).SetHovered(FSlateNoResource()).SetPressed(FSlateNoResource()).SetDisabled(FSlateNoResource()).SetNormalPadding(FMargin(0, 0, 0, 1)).SetPressedPadding(FMargin(0, 1, 0, 0));
		A->Set(TEXT("NoBorder"), N);
		A->Set(TEXT("NormalText"), FTextBlockStyle::GetDefault());
		FScrollBarStyle R;
		R.SetVerticalBackgroundImage(FSlateNoResource()).SetHorizontalBackgroundImage(FSlateNoResource());
		const FLinearColor Thumb = FLinearColor(FColor::FromHex(TEXT("575757")));
		R.SetNormalThumbImage(FSlateRoundedBoxBrush(Thumb, 4.0f)).SetHoveredThumbImage(FSlateRoundedBoxBrush(Thumb, 4.0f)).SetDraggedThumbImage(FSlateRoundedBoxBrush(Thumb, 4.0f));
		A->Set(TEXT("ScrollBar"), R);
		return A;
	}();
	return *S;
}
// ---- boxes that scale or scroll ----
void SScaleBox::Construct(const FArguments& A)
{
	How = A._Stretch;
	Way = A._StretchDirection;
	Own = A._UserSpecifiedScale;
	ChildSlot.HAlign(A._HAlign).VAlign(A._VAlign)[A._Content.Widget];
}
float SScaleBox::ScaleFor(const FSlateVec& Room, const FSlateVec& Wants) const
{
	float S = 1;
	if (Wants.X > 0 && Wants.Y > 0)
	{
		const float X = Room.X / Wants.X, Y = Room.Y / Wants.Y;
		switch (How.Get())
		{
		case EStretch::ScaleToFit: S = std::min(X, Y); break;
		case EStretch::ScaleToFitX: S = X; break;
		case EStretch::ScaleToFitY: S = Y; break;
		case EStretch::ScaleToFill: S = std::max(X, Y); break;
		case EStretch::UserSpecified: case EStretch::UserSpecifiedWithClipping: return Own.Get();
		default: break;
		}
		if (Way.Get() == EStretchDirection::DownOnly) S = std::min(S, 1.0f);
		if (Way.Get() == EStretchDirection::UpOnly) S = std::max(S, 1.0f);
	}
	return S;
}
bool SScaleBox::CustomPrepass(float Scale)
{
	if (How.Get() == EStretch::UserSpecified) Now = Own.Get();
	else if (Area.IsSet() && Counts(ChildSlot.W))
	{
		ChildSlot.W->SlatePrepass(Scale);
		Now = ScaleFor(FSlateVec(Area.GetValue()), ChildSlot.W->GetDesiredSize());
	}
	else Now = 1;
	return true;
}
FVector2D SScaleBox::ComputeDesiredSize(float) const
{
	if (!Counts(ChildSlot.W)) return FVector2D(0, 0);
	const FSlateVec D = ChildSlot.W->GetDesiredSize();
	return How.Get() == EStretch::UserSpecified ? FVector2D(D * Now) : FVector2D(D);
}
void SScaleBox::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	if (!Counts(ChildSlot.W) || !C.Accepts(ChildSlot.W->GetVisibility())) return;
	const FSlateVec D = ChildSlot.W->GetDesiredSize();
	const float S = ScaleFor(G.Size, D);
	Now = S;
	const FArrangedWithin X = AlignWithin(ChildSlot.H, G.Size.X, D.X * S, 0, 0, false), Y = AlignWithin(ChildSlot.V, G.Size.Y, D.Y * S, 0, 0, false);
	const FSlateVec Size(ChildSlot.H == HAlign_Fill ? G.Size.X / S : D.X, ChildSlot.V == VAlign_Fill ? G.Size.Y / S : D.Y);
	C.AddWidget(Lay(G, ChildSlot.W.ToSharedRef(), {X.Offset, Y.Offset}, Size, S));
}
int32 SScaleBox::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2D R(G.Size);
	if (!Area.IsSet() || !Area.GetValue().Equals(R, 0.01)) const_cast<SScaleBox*>(this)->bUnmeasured = true;
	Area = R;
	return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer, Style, bParentEnabled);
}
void SDPIScaler::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	if (!ChildSlot.W.IsValid() || !C.Accepts(ChildSlot.W->GetVisibility())) return;
	const float S = By.Get();
	C.AddWidget(Lay(G, ChildSlot.W.ToSharedRef(), {0, 0}, G.Size / S, S));
}
int32 SScrollBar::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FScrollBarStyle& S = Look ? *Look : FCoreStyle::Get().GetWidgetStyle<FScrollBarStyle>(TEXT("ScrollBar"));
	const float Long = bDown ? G.Size.Y : G.Size.X, Wide = bDown ? G.Size.X : G.Size.Y;
	const float Size = std::max(Long * Shows, 12.0f), At = std::min(From * Long, Long - Size);
	const FSlateVec P = bDown ? FSlateVec(0, At) : FSlateVec(At, 0), Z = bDown ? FSlateVec(Wide, Size) : FSlateVec(Size, Wide);
	const FSlateBrush& Back = bDown ? S.VerticalBackgroundImage : S.HorizontalBackgroundImage;
	FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), &Back, ESlateDrawEffect::None, Back.GetTint(Style) * Style.Tint);
	FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(Z, FSlateLayoutTransform(P)), &S.NormalThumbImage, ESlateDrawEffect::None, S.NormalThumbImage.GetTint(Style) * Style.Tint);
	return Layer + 1;
}
FVector2D SScrollPanel::ComputeDesiredSize(float) const
{
	double A = 0, B = 0;
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		const FSlateVec D = S->W->GetDesiredSize() + S->Pad.Get().GetDesiredSize();
		A += bAcross ? D.X : D.Y;
		B = std::max(B, (double)(bAcross ? D.Y : D.X));
	}
	return bAcross ? FVector2D(A, B) : FVector2D(B, A);
}
void SScrollPanel::OnArrangeChildren(const FGeometry& G, FArrangedChildren& C) const
{
	float At = -std::floor(Offset * G.Scale + 0.5f) / G.Scale;
	for (const auto& S : Children.L)
	{
		if (!Counts(S->W)) continue;
		const FMargin P = S->Pad.Get();
		const FSlateVec D = S->W->GetDesiredSize();
		const FArrangedWithin X = AlignWithin(S->H, G.Size.X, D.X, P.Left, P.Right), Y = AlignWithin(S->V, G.Size.Y, D.Y, P.Top, P.Bottom);
		if (C.Accepts(S->W->GetVisibility()))
			C.AddWidget(bAcross ? Lay(G, S->W.ToSharedRef(), {At + P.Left, Y.Offset}, {D.X, Y.Size}) : Lay(G, S->W.ToSharedRef(), {X.Offset, At + P.Top}, {X.Size, D.Y}));
		At += bAcross ? D.X + P.Across() : D.Y + P.Down();
	}
}
void SScrollBox::Construct(const FArguments& A)
{
	bAcross = A._Orientation == Orient_Horizontal;
	BarShown = A._ScrollBarVisibility;
	Scrolled = A._OnUserScrolled;
	SAssignNew(List, SScrollPanel);
	SAssignNew(Bar, SScrollBar);
	List->bAcross = bAcross;
	Bar->Look = A._ScrollBarStyle;
	Bar->Thick = A._ScrollBarThickness;
	Bar->bDown = !bAcross;
	for (const auto& S : A._Slots) List->Children.Join(S);
	TSharedPtr<SScrollBar> B = Bar;
	const EVisibility Way = BarShown;
	const bool bAlways = A._ScrollBarAlwaysVisible;
	Bar->Vis = TAttribute<EVisibility>::CreateLambda([P = Bar.Get(), Way, bAlways]() { return Way != EVisibility::Visible ? Way : P->bNeeded || bAlways ? EVisibility::Visible : EVisibility::Collapsed; });
	if (A._ExternalScrollbar.IsValid()) Bar->Vis = EVisibility::Collapsed;
	const FMargin P = A._ScrollBarPadding;
	if (bAcross)
		ChildSlot[SNew(SVerticalBox) + SVerticalBox::Slot().FillHeight(1)[SNew(SOverlay) + SOverlay::Slot()[List.ToSharedRef()]] + SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, P.Top, 0, 0))[Bar.ToSharedRef()]];
	else
		ChildSlot[SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[SNew(SOverlay) + SOverlay::Slot()[List.ToSharedRef()]] + SHorizontalBox::Slot().AutoWidth().Padding(FMargin(P.Left, 0, 0, 0))[Bar.ToSharedRef()]];
}
float SScrollBox::GetScrollOffsetOfEnd() const
{
	const FSlateVec W = List->GetDesiredSize(), R = Placed.Size;
	return std::max(0.0f, bAcross ? W.X - R.X : W.Y - R.Y);
}
void SScrollBox::Tick(const FGeometry& G, const double, const float)
{
	const FSlateVec W = List->GetDesiredSize();
	const float Long = bAcross ? W.X : W.Y, Room = bAcross ? G.Size.X : G.Size.Y;
	if (Bring.IsValid())
	{
		// (where the thing asked for stands along the list)
		float At = 0;
		bool bFound = false;
		TArray<const SWidget*> Up;
		for (const SWidget* U = Bring.Get(); U; U = U->Parent) Up.Add(U);
		const FGeometry Whole = FGeometry::MakeRoot(bAcross ? FSlateVec(Long, G.Size.Y) : FSlateVec(G.Size.X, Long), FSlateLayoutTransform());
		const float Was = List->Offset;
		List->Offset = 0;
		TSet<TSharedRef<SWidget>> Find;
		Find.Add(Bring.ToSharedRef());
		TMap<TSharedRef<SWidget>, FArrangedWidget> Found;
		List->FindChildGeometries(Whole, Find, Found);
		float Size = 0;
		if (const FArrangedWidget* F = Found.Find(Bring.ToSharedRef()))
		{
			bFound = true;
			At = bAcross ? F->Geometry.AbsolutePosition.X : F->Geometry.AbsolutePosition.Y;
			Size = bAcross ? F->Geometry.Size.X : F->Geometry.Size.Y;
		}
		List->Offset = Was;
		if (bFound)
		{
			if (BringTo == EDescendantScrollDestination::Center) Asked = At + Size / 2 - Room / 2;
			else if (BringTo == EDescendantScrollDestination::TopOrLeft) Asked = At;
			else if (BringTo == EDescendantScrollDestination::BottomOrRight) Asked = At + Size - Room;
			else if (At < Asked) Asked = At;
			else if (At + Size > Asked + Room) Asked = At + Size - Room;
		}
		Bring = nullptr;
	}
	const float End = std::max(0.0f, Long - Room);
	Asked = FMath::Clamp(Asked, 0.0f, End);
	List->Offset = Asked;
	Bar->SetState(Long > 0 ? Asked / Long : 0, Long > 0 ? std::min(1.0f, Room / Long) : 1);
}
FReply SScrollBox::OnMouseWheel(const FGeometry&, const FPointerEvent& E)
{
	const float Was = Asked;
	Asked = FMath::Clamp(Asked - E.Wheel * 32.0f, 0.0f, GetScrollOffsetOfEnd());
	if (Scrolled.IsBound()) Scrolled.Execute(Asked);
	return Asked != Was ? FReply::Handled() : FReply::Unhandled();
}
// ---- the window: what lies under a point ----
FSlateApplication& FSlateApplication::Get()
{
	static FSlateApplication A;
	return A;
}
static bool PathTo(const TSharedRef<SWidget>& W, const FGeometry& G, const FSlateVec& At, FArrangedChildren& Path, bool bParentHits)
{
	const EVisibility V = W->GetVisibility();
	if (!V.IsVisible()) return false;
	if (W->Clip != EWidgetClipping::Inherit && W->Clip != EWidgetClipping::OnDemand && !G.IsUnderLocation(At)) return false;
	const int32 Mark = Path.List.Num();
	Path.AddWidget(FArrangedWidget(W, G));
	if (V.AreChildrenHitTestVisible())
	{
		FArrangedChildren C(EVisibility::Visible);
		W->ArrangeChildren(G, C);
		// (the one drawn last lies on top)
		std::vector<int32> Order(C.Num());
		for (int32 I = 0; I < C.Num(); ++I) Order[I] = I;
		std::stable_sort(Order.begin(), Order.end(), [&](int32 A, int32 B) { return C[A].Widget->PaintLayer < C[B].Widget->PaintLayer; });
		for (int32 K = C.Num() - 1; K >= 0; --K)
		{
			const FArrangedWidget& E = C[Order[K]];
			if (E.Widget->PaintedAt + 1 < GFrameCounter) continue; // (not drawn: out of the picture)
			if (PathTo(E.Widget, E.Geometry, At, Path, true)) return true;
		}
	}
	if (V.IsHitTestVisible() && G.IsUnderLocation(At)) return true;
	Path.List.SetNum(Mark);
	return false;
}
FWidgetPath FSlateApplication::LocateWindowUnderMouse(const FSlateVec& At, const TArray<TSharedRef<SWindow>>& In, bool bIgnoreEnabled, int32) const
{
	FWidgetPath P;
	for (const TSharedRef<SWindow>& W : In)
	{
		FArrangedChildren C(EVisibility::Visible);
		if (PathTo(W, W->Placed, At, C, true))
		{
			P.TopLevelWindow = W;
			if (!bIgnoreEnabled)
			{
				int32 N = 0;
				while (N < C.Num() && C[N].Widget->IsEnabled()) ++N;
				C.List.SetNum(N);
			}
			P.Widgets = C;
			break;
		}
	}
	return P;
}
TArray<FWidgetAndPointer> FHittestGrid::GetBubblePath(const FSlateVec& At, float, bool, int32) const
{
	TArray<FWidgetAndPointer> O;
	FArrangedChildren C(EVisibility::Visible);
	if (Of && PathTo(Of->AsShared(), Of->Placed, At, C, true))
		for (const FArrangedWidget& E : C) O.Add(FWidgetAndPointer(E));
	return O;
}
bool FSlateApplication::ProcessKeyDownEvent(const FKeyEvent& E)
{
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleKeyDownEvent(*this, E)) return true;
	return OnGameKey ? OnGameKey(E.Key, true) : false;
}
bool FSlateApplication::ProcessKeyUpEvent(const FKeyEvent& E)
{
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleKeyUpEvent(*this, E)) return true;
	return OnGameKey ? OnGameKey(E.Key, false) : false;
}
bool FSlateApplication::ProcessMouseMoveEvent(const FPointerEvent& E, bool)
{
	Pointer = E.At;
	Mouse->At = FVector2D(E.At);
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleMouseMoveEvent(*this, E)) return true;
	const FWidgetPath Now = LocateWindowUnderMouse(E.At, Windows, true);
	for (const TWeakPtr<SWidget>& W : TArray<TWeakPtr<SWidget>>(Over))
	{
		const TSharedPtr<SWidget> K = W.Pin();
		if (K.IsValid() && !Now.ContainsWidget(K.Get())) K->OnMouseLeave(E);
	}
	TArray<TWeakPtr<SWidget>> Next;
	for (const FArrangedWidget& A : Now.Widgets)
	{
		if (!A.Widget->bOver) A.Widget->OnMouseEnter(A.Geometry, E);
		Next.Add(TWeakPtr<SWidget>(A.Kept));
	}
	Over = Next;
	if (Caught.IsValid()) return Caught->OnMouseMove(Caught->Placed, E).IsEventHandled();
	for (int32 I = Now.Widgets.Num() - 1; I >= 0; --I)
		if (Now.Widgets[I].Widget->OnMouseMove(Now.Widgets[I].Geometry, E).IsEventHandled()) return true;
	return false;
}
bool FSlateApplication::ProcessMouseButtonDownEvent(const TSharedPtr<FGenericWindow>&, const FPointerEvent& E)
{
	Held.Add(E.Button);
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleMouseButtonDownEvent(*this, E)) return true;
	const FWidgetPath Now = LocateWindowUnderMouse(E.At, Windows, false);
	for (int32 I = Now.Widgets.Num() - 1; I >= 0; --I)
	{
		const FReply R = Now.Widgets[I].Widget->OnMouseButtonDown(Now.Widgets[I].Geometry, E);
		if (R.IsEventHandled())
		{
			if (R.Catch.IsValid()) Caught = R.Catch;
			return true;
		}
	}
	return OnGameKey ? OnGameKey(E.Button, true) : false;
}
bool FSlateApplication::ProcessMouseButtonDoubleClickEvent(const TSharedPtr<FGenericWindow>&, const FPointerEvent& E)
{
	Held.Add(E.Button);
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleMouseButtonDoubleClickEvent(*this, E)) return true;
	const FWidgetPath Now = LocateWindowUnderMouse(E.At, Windows, false);
	for (int32 I = Now.Widgets.Num() - 1; I >= 0; --I)
	{
		const FReply R = Now.Widgets[I].Widget->OnMouseButtonDoubleClick(Now.Widgets[I].Geometry, E);
		if (R.IsEventHandled())
		{
			if (R.Catch.IsValid()) Caught = R.Catch;
			return true;
		}
	}
	return OnGameKey ? OnGameKey(E.Button, true) : false;
}
bool FSlateApplication::ProcessMouseButtonUpEvent(const FPointerEvent& E)
{
	Held.Remove(E.Button);
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleMouseButtonUpEvent(*this, E)) return true;
	if (Caught.IsValid())
	{
		const TSharedPtr<SWidget> C = Caught;
		Caught = nullptr;
		return C->OnMouseButtonUp(C->Placed, E).IsEventHandled();
	}
	const FWidgetPath Now = LocateWindowUnderMouse(E.At, Windows, false);
	for (int32 I = Now.Widgets.Num() - 1; I >= 0; --I)
		if (Now.Widgets[I].Widget->OnMouseButtonUp(Now.Widgets[I].Geometry, E).IsEventHandled()) return true;
	return OnGameKey ? OnGameKey(E.Button, false) : false;
}
bool FSlateApplication::ProcessMouseWheelOrGestureEvent(const FPointerEvent& E, const FPointerEvent*)
{
	for (const TSharedPtr<IInputProcessor>& P : TArray<TSharedPtr<IInputProcessor>>(Before))
		if (P->HandleMouseWheelOrGestureEvent(*this, E, nullptr)) return true;
	const FWidgetPath Now = LocateWindowUnderMouse(E.At, Windows, false);
	for (int32 I = Now.Widgets.Num() - 1; I >= 0; --I)
		if (Now.Widgets[I].Widget->OnMouseWheel(Now.Widgets[I].Geometry, E).IsEventHandled()) return true;
	return false;
}
