#include "pch.h"
#include "monprvw.h"
#include "helper.h"

using namespace Gdiplus;

#define ADJUSTDPI(x) MulDiv(x, _dpiWindow, 96)

// fix
static const Color CLR_BACK(SPLIT_COLORREF(GetSysColor(COLOR_APPWORKSPACE)));
#ifdef VISTA
static const Color CLR_FILL(0, 0, 0);
#else
static const Color CLR_FILL(0, 84, 166);
#endif
static const Color CLR_TEXT(255, 255, 255);
static const Color CLR_FRAME(58, 110, 197);		// selection outline

CMonitorPreview::CMonitorPreview(SIZE const& sizePreview, int dpi)
{
	_sizePreview = sizePreview;
	_dpiWindow = dpi;
	_bmpMonitor = Gdiplus::Bitmap::FromResource(g_hinst, MAKEINTRESOURCEW(IDB_BITMAP1));

#ifdef VISTA
	_fForceMulMon = TRUE;
#endif
}

CMonitorPreview::~CMonitorPreview()
{
}

HRESULT CMonitorPreview::GetPreviewImage(HBITMAP* pbOut)
{
	_CalculateLayout();
	return _ComposePreview(pbOut);
}

HRESULT CMonitorPreview::GetUpdatedPreviewImage(const MONITORENTRY* pEntries, int cEntries, int iSelected, HBITMAP* pbOut)
{
	*pbOut = nullptr;
	if (pEntries && cEntries >= 0) _entries.assign(pEntries, pEntries + cEntries);
	if (!_entries.empty())
	{
		_sizeCurrentRes = {
			max(1, (int)RECTWIDTH(_entries[0].rcDesktop)),
			max(1, (int)RECTHEIGHT(_entries[0].rcDesktop))
		};
	}

	_ApplyPendingSizes();
	_iSelected = iSelected;

	return GetPreviewImage(pbOut);
}

HRESULT CMonitorPreview::HitTest(POINT pt, int* piIndex)
{
	*piIndex = -1;
	for (int i = (int)_rcIcons.size() - 1; i >= 0; --i)	// topmost first
	{
		if (_rcIcons[i].Contains(pt.x, pt.y))
		{
			*piIndex = i;
			return S_OK;
		}
	}
	return S_FALSE;
}

HRESULT CMonitorPreview::_CalculateLayout()
{
	_rcIcons.clear();
	if (_entries.empty()) return S_OK;

	if (_entries.size() == 1 && _bmpMonitor && !_fForceMulMon)
	{
		int monW = (int)_bmpMonitor->GetWidth();
		int monH = (int)_bmpMonitor->GetHeight();
		int xOff = (_sizePreview.cx / 2) - (monW / 2);
		int yOff = (_sizePreview.cy / 2) - (monH / 2);

		_rcMonitor = { xOff, yOff, monW, monH };

		_rcMonitorInside = {
			_rcMonitor.X + 16,
			_rcMonitor.Y + 17,
			152,
			112
		};

		return S_OK;
	}

	RECT rcAll = _entries[0].rcDesktop;
	int maxMonH = 1;
	for (const auto& e : _entries)
	{
		UnionRect(&rcAll, &rcAll, &e.rcDesktop);
		maxMonH = max(maxMonH, (int)RECTHEIGHT(e.rcDesktop));
	}

	const int pad = ADJUSTDPI(10);
	float scale = min((float)(_sizePreview.cx - 2 * pad) / RECTWIDTH(rcAll),
		(float)(_sizePreview.cy - 2 * pad) / RECTHEIGHT(rcAll));

	// dont let a single monitor fill the whole preview
	scale = min(scale, (_sizePreview.cy * 0.5f) / maxMonH);

	float offX = (_sizePreview.cx - RECTWIDTH(rcAll) * scale) / 2 - rcAll.left * scale;
	float offY = (_sizePreview.cy - RECTHEIGHT(rcAll) * scale) / 2 - rcAll.top * scale;

	for (const auto& e : _entries)
	{
		Rect rc((int)(e.rcDesktop.left * scale + offX), (int)(e.rcDesktop.top * scale + offY),
			(int)(RECTWIDTH(e.rcDesktop) * scale), (int)(RECTHEIGHT(e.rcDesktop) * scale));

		// gap
		rc.Inflate(-ADJUSTDPI(3), -ADJUSTDPI(3));
		if (rc.Width < 1) rc.Width = 1;
		if (rc.Height < 1) rc.Height = 1;

		_rcIcons.push_back(rc);
	}
	return S_OK;
}

HRESULT CMonitorPreview::_ComposePreview(HBITMAP* pbOut)
{
	if (_sizePreview.cx <= 0 || _sizePreview.cy <= 0) return E_FAIL;
	Bitmap bmp(GETSIZE(_sizePreview), PixelFormat32bppARGB);
	Graphics g(&bmp);
	if (_entries.size() == 1 && _bmpMonitor && _bmpMonitor->GetLastStatus() == Ok && !_fForceMulMon)
	{
		g.SetInterpolationMode(InterpolationModeInvalid);

		Color transparentColor(255, 255, 0, 255);
		ImageAttributes imgAttr;
		imgAttr.SetColorKey(transparentColor, transparentColor, ColorAdjustTypeBitmap);
		g.DrawImage(_bmpMonitor, _rcMonitor,
			0, 0, _bmpMonitor->GetWidth(), _bmpMonitor->GetHeight(),
			UnitPixel, &imgAttr);

		Color clrScreen(0, 78, 152);
		_bmpMonitor->GetPixel(16, 17, &clrScreen);

		int taskbarH = 0;
		for (int y = 17 + 112 - 1; y > 17; --y)
		{
			Color c;
			_bmpMonitor->GetPixel(16, y, &c);
			if (c.GetValue() == clrScreen.GetValue()) break;
			++taskbarH;
		}
		if (taskbarH <= 0 || taskbarH >= 112) taskbarH = 11;
		int workH = 112 - taskbarH;

		Rect rcWorkArea(_rcMonitorInside.X, _rcMonitorInside.Y, 152, workH);
		SolidBrush screenBrush(clrScreen);
		g.FillRectangle(&screenBrush, rcWorkArea);

		Rect rcTaskbarDst(_rcMonitorInside.X, _rcMonitorInside.Y + workH, 152, taskbarH);
		g.DrawImage(_bmpMonitor, rcTaskbarDst,
			16, 17 + workH, 152, taskbarH,
			UnitPixel);

		int curW = _sizeCurrentRes.cx > 0 ? _sizeCurrentRes.cx : max(1, (int)RECTWIDTH(_entries[0].rcDesktop));
		int curH = _sizeCurrentRes.cy > 0 ? _sizeCurrentRes.cy : max(1, (int)RECTHEIGHT(_entries[0].rcDesktop));
		int newW = max(1, (int)RECTWIDTH(_entries[0].rcDesktop));
		int newH = max(1, (int)RECTHEIGHT(_entries[0].rcDesktop));

		int workDstW = max(1, MulDiv(152, curW, newW));
		int workDstH = max(1, MulDiv(workH, curH, newH));

		Rect rcWorkDst(_rcMonitorInside.X, _rcMonitorInside.Y, workDstW, workDstH);

		g.SetClip(rcWorkArea);
		g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
		g.DrawImage(_bmpMonitor, rcWorkDst,
			16, 17, 152, workH,
			UnitPixel);
		g.ResetClip();

		return bmp.GetHBITMAP(Color(0, 0, 0), pbOut) == Ok ? S_OK : E_FAIL;
	}

	g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
	g.Clear(CLR_BACK);

	StringFormat fmt;
	fmt.SetAlignment(StringAlignmentCenter);
	fmt.SetLineAlignment(StringAlignmentCenter);

	for (size_t i = 0; i < _rcIcons.size(); ++i)
	{
		const Rect& rc = _rcIcons[i];
		const MONITORENTRY& e = _entries[i];
		BOOL fSel = (int)i == _iSelected;

		if (fSel)
		{
			Rect rcFrame = rc;
			rcFrame.Inflate(ADJUSTDPI(4), ADJUSTDPI(4));
			SolidBrush frame(CLR_FRAME);
			g.FillRectangle(&frame, rcFrame);
		}

		if (e.fAttached)
		{
			SolidBrush fill(CLR_FILL);
			g.FillRectangle(&fill, rc);
		}
		else
		{
			HatchBrush fill(HatchStyle60Percent, CLR_FILL, CLR_BACK);
			g.FillRectangle(&fill, rc);
		}

		Pen border(CLR_TEXT, 1.0f);
		if (!e.fAttached) border.SetDashStyle(DashStyleDot);
		g.DrawRectangle(&border, rc.X, rc.Y, rc.Width - 1, rc.Height - 1);

		WCHAR text[12];
		StringCchPrintf(text, ARRAYSIZE(text), L"%d", e.number);
		if (rc.Height < 8) continue;

		Font font(L"Tahoma", rc.Height * 0.5f, FontStyleBold, UnitPixel);
		SolidBrush txt(CLR_TEXT);
		g.DrawString(text, -1, &font, RectF((REAL)rc.X, (REAL)rc.Y, (REAL)rc.Width, (REAL)rc.Height), &fmt, &txt);
	}

	return bmp.GetHBITMAP(Color(0, 0, 0), pbOut) == Ok ? S_OK : E_FAIL;
}

void CMonitorPreview::_ApplyPendingSizes()
{
	const std::vector<MONITORENTRY> base = _entries;	// positions as Windows has them
	int n = (int)base.size();

	for (int m = 0; m < n; ++m)
	{
		if (!base[m].pendingW || !base[m].pendingH) continue;

		int dW = base[m].pendingW - (int)RECTWIDTH(base[m].rcDesktop);
		int dH = base[m].pendingH - (int)RECTHEIGHT(base[m].rcDesktop);
		if (dW == 0 && dH == 0) continue;

		// a monitor left of / above the primary stays glued on its right / bottom edge, so it grows the other way
		bool fLeft = base[m].rcDesktop.right <= 0;
		bool fUp = base[m].rcDesktop.bottom <= 0;

		for (int k = 0; k < n; ++k)
		{
			if (k == m) continue;
			const RECT& b = base[k].rcDesktop;
			const RECT& r = base[m].rcDesktop;
			if (!fLeft && b.left >= r.right) OffsetRect(&_entries[k].rcDesktop, dW, 0);
			if (fLeft && b.right <= r.left) OffsetRect(&_entries[k].rcDesktop, -dW, 0);
			if (!fUp && b.top >= r.bottom) OffsetRect(&_entries[k].rcDesktop, 0, dH);
			if (fUp && b.bottom <= r.top) OffsetRect(&_entries[k].rcDesktop, 0, -dH);
		}

		if (fLeft) _entries[m].rcDesktop.left -= dW; else _entries[m].rcDesktop.right += dW;
		if (fUp) _entries[m].rcDesktop.top -= dH; else _entries[m].rcDesktop.bottom += dH;
	}
}
