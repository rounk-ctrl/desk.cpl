// MFCColorButton converted to WTL
#pragma once
#include "pch.h"

inline constexpr COLORREF kSysPalette[20] = {
	RGB(255, 255, 255), RGB(0, 0, 0),       RGB(192, 192, 192), RGB(128, 128, 128),
	RGB(255, 0, 0),     RGB(128, 0, 0),     RGB(255, 255, 0),   RGB(128, 128, 0),
	RGB(0, 255, 0),     RGB(0, 128, 0),     RGB(0, 255, 255),   RGB(0, 128, 128),
	RGB(0, 0, 255),     RGB(0, 0, 128),     RGB(255, 0, 255),   RGB(128, 0, 128),
	RGB(192, 220, 192), RGB(166, 202, 240), RGB(255, 251, 240), RGB(160, 160, 164)
};

inline void DrawDropdownArrow(CDCHandle dc, const CRect& rc, COLORREF color)
{
	CPen pen;
	pen.CreatePen(PS_SOLID, 1, color);
	CPenHandle oldPen = dc.SelectPen(pen);

	int cx = rc.CenterPoint().x;
	int cy = rc.CenterPoint().y - 1;
	for (int row = 0; row < 4; ++row)
	{
		int hw = 3 - row;
		dc.MoveTo(cx - hw, cy + row);
		dc.LineTo(cx + hw + 1, cy + row);
	}

	dc.SelectPen(oldPen);
}

inline void DrawPushButton(HWND hWnd, CDCHandle dc, CRect rc, bool bEnabled, bool bHot, bool bPushed, bool bDrawText = false, HFONT hFont = nullptr)
{
	HTHEME hTheme = ::OpenThemeData(hWnd, L"BUTTON");
	if (hTheme)
	{
		int iState = !bEnabled ? PBS_DISABLED : (bPushed ? PBS_PRESSED : (bHot ? PBS_HOT : PBS_NORMAL));
		::DrawThemeBackground(hTheme, dc, BP_PUSHBUTTON, iState, &rc, nullptr);
		if (bDrawText)
		{
			HFONT oldFont = hFont ? dc.SelectFont(hFont) : nullptr;
			::DrawThemeText(hTheme, dc, BP_PUSHBUTTON, iState, L"Other...", 8, DT_CENTER | DT_VCENTER | DT_SINGLELINE, 0, &rc);
			if (hFont) dc.SelectFont(oldFont);
		}
		::CloseThemeData(hTheme);
		return;
	}

	UINT uState = DFCS_BUTTONPUSH | (!bEnabled ? DFCS_INACTIVE : (bPushed ? DFCS_PUSHED : (bHot ? DFCS_HOT : 0)));
	dc.DrawFrameControl(&rc, DFC_BUTTON, uState);
	if (bDrawText)
	{
		HFONT oldFont = hFont ? dc.SelectFont(hFont) : nullptr;
		if (bPushed) rc.OffsetRect(1, 1);
		dc.SetBkMode(TRANSPARENT);
		dc.SetTextColor(::GetSysColor(COLOR_BTNTEXT));
		dc.DrawText(_T("Other..."), 8, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
		if (hFont) dc.SelectFont(oldFont);
	}
}

inline void DrawColorCell(CDCHandle dc, CRect rc, COLORREF color, bool bSelected, bool bHot)
{
	if (bSelected || bHot)
	{
		CBrush brOuter, brInner;
		brOuter.CreateSolidBrush(bHot && !bSelected ? ::GetSysColor(COLOR_HIGHLIGHT) : RGB(0, 0, 0));
		brInner.CreateSolidBrush(RGB(255, 255, 255));
		dc.FrameRect(&rc, brOuter);
		rc.DeflateRect(1, 1);
		dc.FrameRect(&rc, brInner);
		rc.DeflateRect(1, 1);
	}
	else
	{
		dc.DrawEdge(&rc, EDGE_SUNKEN, BF_RECT | BF_ADJUST);
	}
	dc.FillSolidRect(&rc, color);
}

class CWTLColorPopup : public CWindowImpl<CWTLColorPopup>
{
public:
	DECLARE_WND_CLASS_EX(_T("WTLColorPopup"), CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW, COLOR_BTNFACE)

	COLORREF m_clrCurrent = RGB(0, 78, 152);
	COLORREF m_clrCustom = RGB(0, 78, 152);
	COLORREF m_clrResult = RGB(0, 78, 152);
	bool m_bColorPicked = false;
	bool m_bOpenOtherDialog = false;

private:
	static constexpr int kPad = 6, kCell = 22, kGap = 4, kSepY = 137, kBottomY = 144;
	static constexpr int kWidth = kPad * 2 + kCell * 4 + kGap * 3; // 112
	static constexpr int kHeight = kBottomY + kCell + kPad;        // 172

	int m_nHot = -1;
	int m_nPressed = -1;
	CFont m_font;
	bool m_bRunning = false;

	static CRect GetItemRect(int idx)
	{
		if (idx < 20)
		{
			int x = kPad + (idx % 4) * (kCell + kGap);
			int y = kPad + (idx / 4) * (kCell + kGap);
			return CRect(x, y, x + kCell, y + kCell);
		}
		int customX = kPad + 3 * (kCell + kGap);
		return (idx == 20)
			? CRect(kPad, kBottomY, customX - kGap, kBottomY + kCell)
			: CRect(customX, kBottomY, customX + kCell, kBottomY + kCell);
	}

	void Activate(int idx)
	{
		if (idx < 0 || idx > 21) return;
		if (idx == 20)
			m_bOpenOtherDialog = true;
		else
		{
			m_clrResult = (idx < 20) ? kSysPalette[idx] : m_clrCustom;
			m_bColorPicked = true;
		}
		m_bRunning = false;
	}

public:
	BEGIN_MSG_MAP(CWTLColorPopup)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONUP, OnLButtonUp)
		MESSAGE_HANDLER(WM_CAPTURECHANGED, OnCaptureChanged)
	END_MSG_MAP()

	bool TrackPopup(HWND hWndOwner, const CRect& rcBtn)
	{
		NONCLIENTMETRICS ncm = { sizeof(ncm) };
		if (::SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
			m_font.CreateFontIndirect(&ncm.lfMessageFont);

		m_nHot = 21;
		for (int i = 0; i < 20; ++i)
		{
			if (kSysPalette[i] == m_clrCurrent) { m_nHot = i; break; }
		}

		HMONITOR hMon = ::MonitorFromRect(&rcBtn, MONITOR_DEFAULTTONEAREST);
		MONITORINFO mi = { sizeof(mi) };
		::GetMonitorInfo(hMon, &mi);

		int x = (rcBtn.left + kWidth > mi.rcWork.right) ? (mi.rcWork.right - kWidth) : rcBtn.left;
		int y = (rcBtn.bottom + kHeight > mi.rcWork.bottom) ? (rcBtn.top - kHeight) : rcBtn.bottom;
		if (x < mi.rcWork.left) x = mi.rcWork.left;
		if (y < mi.rcWork.top) y = mi.rcWork.top;

		CRect rcWnd(x, y, x + kWidth, y + kHeight);
		Create(hWndOwner, rcWnd, nullptr, WS_POPUP, WS_EX_TOOLWINDOW | WS_EX_TOPMOST);
		ShowWindow(SW_SHOWNOACTIVATE);
		UpdateWindow();

		SetCapture();
		m_bRunning = true;

		MSG msg;
		while (m_bRunning && ::GetMessage(&msg, nullptr, 0, 0))
		{
			if (msg.message == WM_KEYDOWN)
			{
				OnKeyDown(static_cast<UINT>(msg.wParam));
				continue;
			}
			if (msg.message == WM_SYSKEYDOWN || (msg.message == WM_ACTIVATEAPP && !msg.wParam))
				m_bRunning = false;

			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}

		if (::GetCapture() == m_hWnd) ::ReleaseCapture();
		if (IsWindow()) DestroyWindow();
		return m_bColorPicked || m_bOpenOtherDialog;
	}

private:
	LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
	{
		CPaintDC dc(m_hWnd);
		CRect rcClient(0, 0, kWidth, kHeight);
		dc.FillSolidRect(&rcClient, ::GetSysColor(COLOR_BTNFACE));
		dc.DrawEdge(&rcClient, EDGE_RAISED, BF_RECT);

		CRect rcSep(kPad, kSepY, kWidth - kPad, kSepY + 2);
		dc.DrawEdge(&rcSep, EDGE_ETCHED, BF_TOP);

		bool bMatchedGrid = false;
		for (COLORREF c : kSysPalette)
			if (c == m_clrCurrent) { bMatchedGrid = true; break; }

		for (int i = 0; i < 20; ++i)
			DrawColorCell(dc.m_hDC, GetItemRect(i), kSysPalette[i], kSysPalette[i] == m_clrCurrent, m_nHot == i);

		DrawPushButton(m_hWnd, dc.m_hDC, GetItemRect(20), true, m_nHot == 20, m_nPressed == 20, true, m_font);
		DrawColorCell(dc.m_hDC, GetItemRect(21), m_clrCustom, !bMatchedGrid || m_clrCustom == m_clrCurrent, m_nHot == 21);
		return 0;
	}

	LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL&) { return TRUE; }

	LRESULT OnMouseMove(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		CPoint pt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
		int hit = -1;
		for (int i = 0; i < 22; ++i)
			if (GetItemRect(i).PtInRect(pt)) { hit = i; break; }

		if (hit != m_nHot) { m_nHot = hit; Invalidate(FALSE); }
		return 0;
	}

	LRESULT OnLButtonDown(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		CPoint pt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
		if (!CRect(0, 0, kWidth, kHeight).PtInRect(pt)) { m_bRunning = false; return 0; }
		m_nPressed = m_nHot;
		if (m_nPressed >= 0) Invalidate(FALSE);
		return 0;
	}

	LRESULT OnLButtonUp(UINT, WPARAM, LPARAM lParam, BOOL&)
	{
		CPoint pt(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
		int pressed = m_nPressed;
		m_nPressed = -1;
		if (m_nHot >= 0 && GetItemRect(m_nHot).PtInRect(pt) && (pressed == -1 || m_nHot == pressed))
			Activate(m_nHot);
		else
			Invalidate(FALSE);
		return 0;
	}

	LRESULT OnCaptureChanged(UINT, WPARAM, LPARAM, BOOL&) { m_bRunning = false; return 0; }

	void OnKeyDown(UINT vk)
	{
		if (vk == VK_ESCAPE) { m_bRunning = false; return; }
		if (vk == VK_RETURN || vk == VK_SPACE) { Activate(m_nHot); return; }

		if (m_nHot < 0) m_nHot = 0;
		else if (vk == VK_LEFT)  m_nHot = (m_nHot > 0) ? m_nHot - 1 : 21;
		else if (vk == VK_RIGHT) m_nHot = (m_nHot < 21) ? m_nHot + 1 : 0;
		else if (vk == VK_DOWN)
		{
			if (m_nHot < 16) m_nHot += 4;
			else if (m_nHot < 20) m_nHot = (m_nHot == 19) ? 21 : 20;
		}
		else if (vk == VK_UP)
		{
			if (m_nHot == 21) m_nHot = 19;
			else if (m_nHot == 20) m_nHot = 16;
			else if (m_nHot >= 4) m_nHot -= 4;
		}
		Invalidate(FALSE);
	}
};

class CWTLColorButton : public CWindowImpl<CWTLColorButton, CButton>
{
public:
	DECLARE_WND_SUPERCLASS(_T("WTLColorButton"), CButton::GetWndClassName())

	COLORREF GetColor() const { return m_clrColor; }
	void SetColor(COLORREF color)
	{
		m_clrColor = color;
		if (color != CLR_NONE && color != CLR_DEFAULT)
			m_clrCustom = color;
		if (IsWindow()) Invalidate(FALSE);
	}

	BEGIN_MSG_MAP(CWTLColorButton)
		MESSAGE_HANDLER(WM_PAINT, OnPaint)
		MESSAGE_HANDLER(WM_ERASEBKGND, OnEraseBkgnd)
		MESSAGE_HANDLER(WM_MOUSEMOVE, OnMouseMove)
		MESSAGE_HANDLER(WM_MOUSELEAVE, OnMouseLeave)
		MESSAGE_HANDLER(WM_LBUTTONDOWN, OnLButtonDown)
		MESSAGE_HANDLER(WM_LBUTTONDBLCLK, OnLButtonDown)
		MESSAGE_HANDLER(WM_KEYDOWN, OnKeyDown)
		MESSAGE_HANDLER(WM_SETFOCUS, OnStateInvalidate)
		MESSAGE_HANDLER(WM_KILLFOCUS, OnStateInvalidate)
		MESSAGE_HANDLER(WM_ENABLE, OnStateInvalidate)
	END_MSG_MAP()

private:
	COLORREF m_clrColor = RGB(0, 78, 152);
	COLORREF m_clrCustom = RGB(0, 78, 152);
	bool m_bHot = false;
	bool m_bPushed = false;
	bool m_bTracking = false;

	void ShowColorPopup()
	{
		if (m_bPushed || !IsWindowEnabled()) return;

		m_bPushed = true;
		Invalidate(FALSE);

		CRect rcBtn;
		GetWindowRect(&rcBtn);

		CWTLColorPopup popup;
		popup.m_clrCurrent = m_clrColor;
		popup.m_clrCustom = m_clrCustom;
		bool bChanged = popup.TrackPopup(GetParent(), rcBtn);

		m_bPushed = false;
		Invalidate(FALSE);
		if (!bChanged) return;

		if (popup.m_bOpenOtherDialog)
		{
			static COLORREF s_custColors[16] = {0};
			CHOOSECOLOR cc = { sizeof(cc), m_hWnd, nullptr, m_clrColor, s_custColors, CC_FULLOPEN | CC_RGBINIT };
			if (::ChooseColor(&cc))
			{
				m_clrColor = m_clrCustom = cc.rgbResult;
				Invalidate(FALSE);
				::SendMessage(GetParent(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(), BN_CLICKED), (LPARAM)m_hWnd);
			}
		}
		else if (popup.m_bColorPicked)
		{
			m_clrColor = popup.m_clrResult;
			Invalidate(FALSE);
			::SendMessage(GetParent(), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(), BN_CLICKED), (LPARAM)m_hWnd);
		}
	}

	LRESULT OnPaint(UINT, WPARAM, LPARAM, BOOL&)
	{
		CPaintDC dc(m_hWnd);
		CRect rcClient;
		GetClientRect(&rcClient);

		bool bEnabled = IsWindowEnabled() != FALSE;
		DrawPushButton(m_hWnd, dc.m_hDC, rcClient, bEnabled, m_bHot, m_bPushed);

		CRect rcInner = rcClient;
		rcInner.DeflateRect(MulDiv(4, GetDpiForWindow(m_hWnd), 96), MulDiv(4, GetDpiForWindow(m_hWnd), 96));
		if (m_bPushed) rcInner.OffsetRect(1, 1);

		CRect rcArrow = rcInner;
		rcArrow.left = (rcInner.right - 14 > rcInner.left) ? (rcInner.right - 14) : rcInner.left;
		DrawDropdownArrow(dc.m_hDC, rcArrow, ::GetSysColor(bEnabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));

		if (rcArrow.left > rcInner.left + 4)
		{
			CPen penSep;
			penSep.CreatePen(PS_SOLID, 1, ::GetSysColor(COLOR_BTNSHADOW));
			CPenHandle oldPen = dc.SelectPen(penSep);
			dc.MoveTo(rcArrow.left - 1, rcInner.top);
			dc.LineTo(rcArrow.left - 1, rcInner.bottom);
			dc.SelectPen(oldPen);
		}

		CRect rcSwatch = rcInner;
		rcSwatch.right = rcArrow.left - 4;
		if (rcSwatch.Width() > 2 && rcSwatch.Height() > 2)
		{
			if (bEnabled && m_clrColor != CLR_NONE && m_clrColor != CLR_DEFAULT)
			{
				dc.FillSolidRect(&rcSwatch, m_clrColor);

				CBrush brBorder;
				brBorder.CreateSolidBrush(::GetSysColor(bEnabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT));
				dc.FrameRect(&rcSwatch, brBorder);
			}
		}

		if (::GetFocus() == m_hWnd && bEnabled)
		{
			CRect rcFocus = rcClient;
			rcFocus.DeflateRect(3, 3);
			dc.DrawFocusRect(&rcFocus);
		}
		return 0;
	}

	LRESULT OnEraseBkgnd(UINT, WPARAM, LPARAM, BOOL&) { return TRUE; }

	LRESULT OnMouseMove(UINT, WPARAM, LPARAM, BOOL&)
	{
		if (!m_bTracking)
		{
			TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, m_hWnd, 0 };
			m_bTracking = ::_TrackMouseEvent(&tme) != FALSE;
		}
		if (!m_bHot) { m_bHot = true; Invalidate(FALSE); }
		return 0;
	}

	LRESULT OnMouseLeave(UINT, WPARAM, LPARAM, BOOL&) { m_bHot = m_bTracking = false; Invalidate(FALSE); return 0; }
	LRESULT OnLButtonDown(UINT, WPARAM, LPARAM, BOOL&) { SetFocus(); ShowColorPopup(); return 0; }

	LRESULT OnKeyDown(UINT, WPARAM wParam, LPARAM, BOOL& bHandled)
	{
		if (wParam == VK_SPACE || wParam == VK_RETURN || wParam == VK_DOWN || wParam == VK_F4)
		{
			ShowColorPopup();
			return 0;
		}
		bHandled = FALSE;
		return 0;
	}

	LRESULT OnStateInvalidate(UINT, WPARAM, LPARAM, BOOL& bHandled) { Invalidate(FALSE); bHandled = FALSE; return 0; }
};
