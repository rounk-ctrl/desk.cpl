/* ---------------------------------------------------------
* SettingsPage.cpp
*
* Responsible for the "Settings" tab
*
------------------------------------------------------------*/

#include "pch.h"
#include "SettingsPage.h"
#include "helper.h"
#include "desk.h"
#include "ThemeChngDlg.h"

typedef void (WINAPI* ShowAdapterSettings_t)(HWND hwnd, HINSTANCE hinst, const char* mon);
ShowAdapterSettings_t ShowAdapterSettings;
EXTERN_C IMAGE_DOS_HEADER __ImageBase;
static const WCHAR szIdentifyClass[] = L"MonitorIdentifyWnd";
static LRESULT CALLBACK IdentifyWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
	case WM_CREATE:
		SetTimer(hwnd, 1, 3000, NULL);
		return 0;

	case WM_TIMER:
		DestroyWindow(hwnd);
		return 0;

	case WM_ERASEBKGND:
		return 1;

	case WM_PAINT:
	{
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);

		RECT rc;
		GetClientRect(hwnd, &rc);

		WCHAR text[12];
		StringCchPrintf(text, ARRAYSIZE(text), L"%d", (int)GetWindowLongPtr(hwnd, GWLP_USERDATA));

		HFONT font = CreateFont(-(rc.bottom * 9 / 10), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Arial");
		HGDIOBJ old = SelectObject(hdc, font);

		SetBkMode(hdc, TRANSPARENT);
		SetTextColor(hdc, RGB(255, 255, 255));

		TEXTMETRIC tm;
		GetTextMetrics(hdc, &tm);
		int capH = (tm.tmHeight - tm.tmInternalLeading) * 716 / 1000;

		SetTextAlign(hdc, TA_CENTER | TA_BASELINE);
		TextOut(hdc, rc.right / 2, rc.bottom / 2 + capH / 2, text, lstrlen(text));

		SelectObject(hdc, old);
		DeleteObject(font);
		EndPaint(hwnd, &ps);
		return 0;
	}
	}
	return DefWindowProc(hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK MonPreviewSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR dwRefData)
{
	CSettingsDlgProc* pSettingsDlgProc = (CSettingsDlgProc*)dwRefData;
	if (msg == WM_LBUTTONDOWN)
	{
		POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
		pSettingsDlgProc->OnPreviewClick(pt);

		return 0;
	}
	if (msg == WM_LBUTTONDBLCLK)
	{
		POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
		pSettingsDlgProc->OnPreviewDoubleClick(pt);
		return 0;
	}
	return DefSubclassProc(hwnd, msg, wParam, lParam);
}

CSettingsDlgProc::CSettingsDlgProc()
{
#ifdef VISTA
	UINT nTemplate = IDD_SETTINGSDLGMULTI;
#else
	UINT nTemplate = GetSystemMetrics(SM_CMONITORS) > 1 ? IDD_SETTINGSDLGMULTI : IDD_SETTINGSDLG;
#endif
	m_psp.pszTemplate = MAKEINTRESOURCE(nTemplate);
}

void CSettingsDlgProc::OnPreviewClick(POINT pt)
{
	if (_pMonPreview)
	{
		int index;
		if (SUCCEEDED(_pMonPreview->HitTest(pt, &index)) && index != -1)
		{
			ComboBox_SetCurSel(_cmbMonitors, index);
			_iSelMonitor = ComboBox_GetCurSel(_cmbMonitors);

			_LoadMonitorModes();
			_UpdateMonitorCheckboxes();
			_UpdateMonitorPreview();
		}
	}
}

void CSettingsDlgProc::OnPreviewDoubleClick(POINT pt)
{
	if (_pMonPreview)
	{
		int index = -1;
		if (SUCCEEDED(_pMonPreview->HitTest(pt, &index)) && index != -1)
		{
			OnPreviewClick(pt);
			BOOL bHandled = TRUE;
			OnAdvanced(BN_CLICKED, 1802, GetDlgItem(1802), bHandled);
		}
	}
}

BOOL CSettingsDlgProc::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	_cmbMonitors = GetDlgItem(1800);
	_mulMonPreview = GetDlgItem(1801);
	_textDisplay = GetDlgItem(1811);
	_monPreview = GetDlgItem(1812);
	_chkPrimary = GetDlgItem(1806);
	_chkExtend = GetDlgItem(1805);
	_textCurrentRes = GetDlgItem(1814);
	_trackResolution = GetDlgItem(1808);
	_cmbColors = GetDlgItem(1807);
	_clrPreview = GetDlgItem(1813);

	if (_mulMonPreview) SetWindowSubclass(_mulMonPreview, MonPreviewSubclassProc, 0, (DWORD_PTR)this);

	_GetDisplayMonitors();
	if (ComboBox_GetCount(_cmbMonitors) == 0) return 0;

	_SelectCurrentMonitor();
	_iSelMonitor = max(0, ComboBox_GetCurSel(_cmbMonitors));

	_GetAllModes();
	_StackDetachedMonitors();
	_LoadMonitorModes();			// also builds the color list
	_UpdateMonitorCheckboxes();
	_UpdateMonitorPreview();

	HMODULE hDisplay = LoadLibraryEx(L"display.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if (hDisplay) ShowAdapterSettings = (ShowAdapterSettings_t)GetProcAddress(hDisplay, "ShowAdapterSettings");
	return 0;
}

LRESULT CSettingsDlgProc::OnHScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	HWND wnd = (HWND)lParam;
	if (wnd == _trackResolution)
	{
		int interactionType = LOWORD(wParam);
		int pos = 0;
		if (interactionType == TB_THUMBPOSITION || interactionType == TB_THUMBTRACK)
		{
			pos = HIWORD(wParam);
		}
		else
		{
			pos = (int)SendMessage(wnd, TBM_GETPOS, 0, 0);
		}

		_SetTrackbarModes(pos);
		_UpdateMonitorPreview();
		SetModified(TRUE);
	}
	return 0;
}

BOOL CSettingsDlgProc::OnMonitorChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	_iSelMonitor = max(0, ComboBox_GetCurSel(_cmbMonitors));
	_LoadMonitorModes();
	_UpdateMonitorCheckboxes();
	_UpdateMonitorPreview();
	return 0;
}

BOOL CSettingsDlgProc::OnPrimaryClicked(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	if (_iSelMonitor < 0 || _iSelMonitor >= (int)_monitors.size()) return 0;
	if (_iSelMonitor == _iDefMonitor || !_monitors[_iSelMonitor].fAttached) return 0;

	_iDefMonitor = _iSelMonitor;

	LONG dx = _monitors[_iDefMonitor].rcDesktop.left;
	LONG dy = _monitors[_iDefMonitor].rcDesktop.top;
	if (dx != 0 || dy != 0)
	{
		for (size_t i = 0; i < _monitors.size(); ++i)
		{
			if (_monitors[i].fAttached)
			{
				OffsetRect(&_monitors[i].rcDesktop, -dx, -dy);
			}
		}
	}

	_StackDetachedMonitors();
	_UpdateMonitorCheckboxes();
	_UpdateMonitorPreview();
	SetModified(TRUE);
	return 0;
}

BOOL CSettingsDlgProc::OnTroubleshoot(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	DWORD cbData = 0;
	DWORD type = 0;
	WCHAR path[MAX_PATH] = L"https://support.microsoft.com/en-us/windows/troubleshoot-external-monitor-connections-in-windows-10-5b46f4a4-9634-06bb-7622-f960facdfd49";

	LONG status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
		L"TroubleshootUrl", RRF_RT_REG_SZ, &type, nullptr, &cbData);
	if (status == ERROR_SUCCESS)
	{
		wchar_t* buffer = (wchar_t*)malloc(cbData);
		status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
			L"TroubleshootUrl", RRF_RT_REG_SZ, &type, buffer, &cbData);

		if (status == ERROR_SUCCESS && buffer)
		{
			lstrcpy(path, buffer);
			free(buffer);
		}
	}
	ShellExecute(m_hWnd, L"open", path, nullptr, nullptr, SW_SHOWNORMAL);
	return 0;
}

BOOL CSettingsDlgProc::OnIdentify(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	HINSTANCE hInst = (HINSTANCE)&__ImageBase;

	WNDCLASSEX wc = { sizeof(wc) };
	wc.lpfnWndProc = IdentifyWndProc;
	wc.hInstance = hInst;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.lpszClassName = szIdentifyClass;
	RegisterClassEx(&wc);

	for (size_t i = 0; i < _monitors.size(); ++i)
	{
		if (!_monitors[i].fAttached) continue;

		const RECT& rc = _monitors[i].rcDesktop;

		HWND wnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
			szIdentifyClass, L"", WS_POPUP,
			rc.left, rc.top, RECTWIDTH(rc), RECTHEIGHT(rc),
			m_hWnd, NULL, hInst, NULL);
		if (!wnd) continue;

		SetLayeredWindowAttributes(wnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
		::SetWindowLongPtr(wnd, GWLP_USERDATA, _monitors[i].number);
		::ShowWindow(wnd, SW_SHOWNOACTIVATE);
	}
	return 0;
}

BOOL CSettingsDlgProc::OnAdvanced(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	if (ShowAdapterSettings)
	{
		ShowAdapterSettings(m_hWnd, (HINSTANCE)&__ImageBase, std::to_string(_iSelMonitor).c_str());
	}
	return 0;
}

BOOL CSettingsDlgProc::OnApply()
{
	std::vector<int> changed;
	BOOL fRestart = FALSE;
	BOOL resChange = FALSE;

	for (int m = 0; m < (int)_arrResInfo.size(); ++m)
	{
		MONITORRES& mon = _arrResInfo[m];
		if (mon.modes.empty()) continue;

		const RESINFO& info = mon.modes[mon.selected];
		if (info.width != mon.current.width || info.height != mon.current.height) resChange = TRUE;

		LPCWSTR devName = (LPCWSTR)ComboBox_GetItemData(_cmbMonitors, m);

		DEVMODE dm = {};
		dm.dmSize = sizeof(dm);
		dm.dmPelsWidth = info.width;
		dm.dmPelsHeight = info.height;
		dm.dmPosition.x = _monitors[m].rcDesktop.left;
		dm.dmPosition.y = _monitors[m].rcDesktop.top;
		dm.dmFields = DM_POSITION | DM_PELSWIDTH | DM_PELSHEIGHT;

		DWORD dwFlags = CDS_UPDATEREGISTRY | CDS_NORESET;
		if (m == _iDefMonitor) dwFlags |= CDS_SET_PRIMARY;

		LONG ret = ChangeDisplaySettingsEx(devName, &dm, NULL, dwFlags, NULL);
		if (ret == DISP_CHANGE_SUCCESSFUL) changed.push_back(m);
		else if (ret == DISP_CHANGE_RESTART) fRestart = TRUE;
	}

	if (!changed.empty() || fRestart)
	{
		LONG commitRet = ChangeDisplaySettingsEx(NULL, NULL, NULL, 0, NULL);
		if (commitRet == DISP_CHANGE_RESTART) fRestart = TRUE;
		else if (commitRet != DISP_CHANGE_SUCCESSFUL) changed.clear();
	}

	if (fRestart)
	{
		HWND hSheet = ::GetParent(m_hWnd);
		PropSheet_RebootSystem(hSheet);
		::PostMessage(hSheet, PSM_PRESSBUTTON, PSBTN_OK, 0);
	}

	if (changed.empty()) return 0;

	BOOL fRevert = FALSE;
	if (resChange)
	{
		CThemeChngDlg dlg;
		fRevert = dlg.DoModal() == 1;
	}

	for (int m : changed)
	{
		MONITORRES& mon = _arrResInfo[m];
		if (fRevert)
		{
			DEVMODE dm = {};
			dm.dmSize = sizeof(dm);
			dm.dmPelsWidth = mon.current.width;
			dm.dmPelsHeight = mon.current.height;
			dm.dmPosition.x = _savedMonitors[m].rcDesktop.left;
			dm.dmPosition.y = _savedMonitors[m].rcDesktop.top;
			dm.dmFields = DM_POSITION | DM_PELSWIDTH | DM_PELSHEIGHT;

			DWORD dwFlags = CDS_UPDATEREGISTRY | CDS_NORESET;
			ChangeDisplaySettingsEx((LPCWSTR)ComboBox_GetItemData(_cmbMonitors, m), &dm, NULL, dwFlags, NULL);
			mon.selected = _FindModeIndex(mon, mon.current.width, mon.current.height);
		}
		else
		{
			mon.current.width = mon.modes[mon.selected].width;
			mon.current.height = mon.modes[mon.selected].height;
			_savedMonitors[m] = _monitors[m];
		}
	}
	ChangeDisplaySettingsEx(NULL, NULL, NULL, 0, NULL);

	_GetDisplayMonitors();		// positions may have shifted
	ComboBox_SetCurSel(_cmbMonitors, _iSelMonitor);

	_StackDetachedMonitors();
	_LoadMonitorModes();
	_UpdateMonitorCheckboxes();
	_UpdateMonitorPreview();
	return 0;
}

void CSettingsDlgProc::_GetDisplayMonitors()
{
	ComboBox_ResetContent(_cmbMonitors);
	_monitors.clear();
	_iDefMonitor = -1;
	int count = 1;
	RESINFO minRes = {};

	DISPLAY_DEVICE dev = {};
	dev.cb = sizeof(DISPLAY_DEVICE);
	for (int i = 0; EnumDisplayDevices(NULL, i, &dev, NULL); ++i)
	{
		BOOL fAdapterAttached = (dev.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) != 0;

		bool found = false;
		char monitorName[14] = { 0 };

		DISPLAY_DEVICE ddMon = {};
		ddMon.cb = sizeof(ddMon);
		for (int j = 0; EnumDisplayDevices(dev.DeviceName, j, &ddMon, EDD_GET_DEVICE_INTERFACE_NAME); ++j)
		{
			if (fAdapterAttached ? !(ddMon.StateFlags & DISPLAY_DEVICE_ACTIVE)
				: !(ddMon.StateFlags & DISPLAY_DEVICE_ATTACHED))
				continue;

			found = false;
			monitorName[0] = '\0';

			HDEVINFO hDevInfo = NULL;
			hDevInfo = SetupDiGetClassDevs(&GUID_DEVINTERFACE_MONITOR, NULL, NULL, DIGCF_DEVICEINTERFACE);

			SP_DEVICE_INTERFACE_DATA ifData = { sizeof(ifData) };
			SP_DEVINFO_DATA devInfo = { sizeof(devInfo) };

			HKEY key = (HKEY)INVALID_HANDLE_VALUE;
			if (SetupDiOpenDeviceInterface(hDevInfo, ddMon.DeviceID, 0, &ifData))
			{
				SetupDiGetDeviceInterfaceDetail(hDevInfo, &ifData, NULL, 0, NULL, &devInfo);
				key = SetupDiOpenDevRegKey(hDevInfo, &devInfo, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
			}
			if (key != INVALID_HANDLE_VALUE)
			{
				BYTE* value;
				DWORD dwSize = 0;
				HRESULT hr = RegGetValue(key, NULL, L"EDID", RRF_RT_REG_BINARY, NULL, NULL, &dwSize);

				value = (BYTE*)malloc(dwSize);
				hr = RegGetValue(key, NULL, L"EDID", RRF_RT_REG_BINARY, NULL, value, &dwSize);

				for (DWORD k = 0; k + 18 <= dwSize; k++)
				{
					// https://en.wikipedia.org/wiki/Extended_Display_Identification_Data#Monitor_Descriptors

					if (value[k] == 0x00 && value[k + 1] == 0x00 &&
						value[k + 2] == 0x00 && value[k + 3] == 0xFC &&
						value[k + 4] == 0x00)
					{
						found = true;
						memcpy(monitorName, &value[k + 5], 13);
						monitorName[13] = '\0';

						StrTrimA(monitorName, " ");
						break;
					}
				}
				free(value);
			}

			CA2W wideName(monitorName);
			CString name;
			name.FormatMessage(
				2641,
				count,
				found ? wideName : ddMon.DeviceString,
				dev.DeviceString
			);

			int index = ComboBox_AddString(_cmbMonitors, name);
			ComboBox_SetItemData(_cmbMonitors, index, StrDup(dev.DeviceName));	// used to find current monitor later 
			count++;

			DEVMODE dm = {};
			dm.dmSize = sizeof(dm);

			MONITORENTRY entry = {};
			entry.number = index + 1;
			entry.fAttached = fAdapterAttached;

			if (EnumDisplaySettings(dev.DeviceName, fAdapterAttached ? ENUM_CURRENT_SETTINGS : ENUM_REGISTRY_SETTINGS, &dm))
			{
				entry.rcDesktop = { dm.dmPosition.x, dm.dmPosition.y,
					dm.dmPosition.x + (LONG)dm.dmPelsWidth, dm.dmPosition.y + (LONG)dm.dmPelsHeight };
			}
			_monitors.push_back(entry);

			if ((dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) && _iDefMonitor == -1) _iDefMonitor = index;

			// cleanup
			SetupDiDeleteDeviceInterfaceData(hDevInfo, &ifData);
			SetupDiDestroyDeviceInfoList(hDevInfo);
			RegCloseKey(key);
		}
	}

	if (_iDefMonitor < 0) _iDefMonitor = 0;
	_savedMonitors = _monitors;
}

void CSettingsDlgProc::_SelectCurrentMonitor()
{
	POINT pt;
	GetCursorPos(&pt);
	HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);

	MONITORINFOEX mi = { sizeof(mi) };
	GetMonitorInfo(hMon, &mi);

	int count = ComboBox_GetCount(_cmbMonitors);
	if (count == 1)
	{
		::ShowWindow(_cmbMonitors, SW_HIDE);
		::ShowWindow(_chkExtend, SW_HIDE);
		::ShowWindow(GetDlgItem(1822), SW_HIDE);
		::ShowWindow(GetDlgItem(1819), SW_HIDE);
		::ShowWindow(_chkPrimary, SW_HIDE);


		ComboBox_SetCurSel(_cmbMonitors, 0);
		int leng = ComboBox_GetLBTextLen(_cmbMonitors, 0);
		WCHAR* name = (WCHAR*)malloc((leng + 1) * sizeof(WCHAR));
		ComboBox_GetLBText(_cmbMonitors, 0, name);

		WCHAR finalName[64];
		StringCchPrintf(finalName, ARRAYSIZE(finalName), L"%s", name + 3);
		::SetWindowText(_textDisplay, finalName);
		free(name);
	}
	else
	{
		::ShowWindow(_textDisplay, SW_HIDE);
		ComboBox_SetCurSel(_cmbMonitors, _iDefMonitor);
	}
}


bool Compare(const RESINFO& a, const RESINFO& b)
{
	if (a.width != b.width)
	{
		return a.width < b.width;
	}
	return a.height < b.height;
}

void CSettingsDlgProc::_GetAllModes()
{
	_arrResInfo.clear();

	int count = ComboBox_GetCount(_cmbMonitors);
	for (int m = 0; m < count; ++m)
	{
		LPCWSTR data = (LPCWSTR)ComboBox_GetItemData(_cmbMonitors, m);

		MONITORRES mon;
		mon.current = {};

		DEVMODE devMode = {};
		devMode.dmSize = sizeof(devMode);

		// do current
		if (EnumDisplaySettings(data, ENUM_CURRENT_SETTINGS, &devMode))
		{
			mon.current.width = devMode.dmPelsWidth;
			mon.current.height = devMode.dmPelsHeight;
			mon.current.bpp = devMode.dmBitsPerPel;
			mon.current.freq = devMode.dmDisplayFrequency;
		}

		// do all modes of this display
		for (DWORD i = 0; EnumDisplaySettings(data, i, &devMode); ++i)
		{
			BOOL exists = FALSE;
			for (size_t j = 0; j < mon.modes.size(); j++)
			{
				if (mon.modes[j].width == devMode.dmPelsWidth &&
					mon.modes[j].height == devMode.dmPelsHeight)
				{
					exists = TRUE;
					break;
				}
			}
			if (!exists) mon.modes.push_back({ devMode.dmPelsWidth, devMode.dmPelsHeight });

			if (std::find(mon.bpps.begin(), mon.bpps.end(), devMode.dmBitsPerPel) == mon.bpps.end())
				mon.bpps.push_back(devMode.dmBitsPerPel);
		}

		std::sort(mon.modes.begin(), mon.modes.end(), Compare);
		std::sort(mon.bpps.begin(), mon.bpps.end());
		mon.selected = _FindModeIndex(mon, mon.current.width, mon.current.height);

		_arrResInfo.push_back(mon);
	}
}

int CSettingsDlgProc::_FindModeIndex(const MONITORRES& mon, DWORD w, DWORD h)
{
	for (int i = 0; i < (int)mon.modes.size(); ++i)
	{
		if (mon.modes[i].width == w && mon.modes[i].height == h) return i;
	}
	return 0;
}

void CSettingsDlgProc::_LoadMonitorModes()
{
	if (_iSelMonitor < 0 || _iSelMonitor >= (int)_arrResInfo.size()) return;
	MONITORRES& mon = _arrResInfo[_iSelMonitor];
	if (mon.modes.empty()) return;

	SendMessage(_trackResolution, TBM_SETRANGE, TRUE, MAKELPARAM(0, mon.modes.size() - 1));
	_SetTrackbarModes(mon.selected);
	_BuildColorList();
}

void CSettingsDlgProc::_SetTrackbarModes(int modenum)
{
	MONITORRES& mon = _arrResInfo[_iSelMonitor];
	mon.selected = modenum;
	SendMessage(_trackResolution, TBM_SETPOS, TRUE, (LPARAM)modenum);

	CString str;
	str.Format(2661, mon.modes[modenum].width, mon.modes[modenum].height);
	::SetWindowText(_textCurrentRes, str);

	if (_iSelMonitor < (int)_monitors.size())
	{
		_monitors[_iSelMonitor].pendingW = mon.modes[modenum].width;
		_monitors[_iSelMonitor].pendingH = mon.modes[modenum].height;
		_UpdateMonitorPreview();
	}
}

void CSettingsDlgProc::_BuildColorList()
{
	if (_iSelMonitor < 0 || _iSelMonitor >= (int)_arrResInfo.size()) return;
	MONITORRES& mon = _arrResInfo[_iSelMonitor];
	ComboBox_ResetContent(_cmbColors);


	COLORMODES modes{};
	for (int i = 0; i < mon.bpps.size(); ++i)
	{
		if (mon.bpps[i] == 4)
		{
			int index = ComboBox_AddString(_cmbColors, CString(MAKEINTRESOURCE(2655)));
			ComboBox_SetItemData(_cmbColors, index, 4);
		}
		if (mon.bpps[i] == 8)
		{
			int index = ComboBox_AddString(_cmbColors, CString(MAKEINTRESOURCE(2656)));
			ComboBox_SetItemData(_cmbColors, index, 8);
		}
		if (mon.bpps[i] == 16)
		{
			int index = ComboBox_AddString(_cmbColors, CString(MAKEINTRESOURCE(2658)));
			ComboBox_SetItemData(_cmbColors, index, 16);
		}
		if (mon.bpps[i] == 24)
		{
			int index = ComboBox_AddString(_cmbColors, CString(MAKEINTRESOURCE(2659)));
			ComboBox_SetItemData(_cmbColors, index, 24);
		}
		if (mon.bpps[i] == 32)
		{
			int index = ComboBox_AddString(_cmbColors, CString(MAKEINTRESOURCE(2660)));
			ComboBox_SetItemData(_cmbColors, index, 32);
		}
	}

	ComboBox_SetCurSel(_cmbColors, 0);
	for (int i = 0; i < ComboBox_GetCount(_cmbColors); ++i)
	{
		int bpp = (int)ComboBox_GetItemData(_cmbColors, i);
		if (bpp == mon.current.bpp)
		{
			ComboBox_SetCurSel(_cmbColors, i);
		}
	}
	_UpdateColorPreview();
}

void CSettingsDlgProc::_UpdateColorPreview()
{
	int index = ComboBox_GetCurSel(_cmbColors);
	int bpp = (int)ComboBox_GetItemData(_cmbColors, index);

	int img = 120;
	switch (bpp)
	{
	case 8:
		img += 1;
		break;
	case 16:
		img += 3;
		break;
	case 24:
		img += 4;
		break;
	case 32:
		img += 5;
		break;
	default:
		break;
	}

	SIZE size = GetClientSIZE(_clrPreview);
	HBITMAP bmp = (HBITMAP)LoadImage(g_hinst, MAKEINTRESOURCE(img), IMAGE_BITMAP, size.cx, 0, LR_DEFAULTCOLOR);
	Static_SetBitmap(_clrPreview, bmp);
}

void CSettingsDlgProc::_UpdateMonitorPreview()
{
	HWND wnd = _mulMonPreview;
	if (!wnd) wnd = _monPreview;

	if (!_pMonPreview)
		_pMonPreview = Microsoft::WRL::Make<CMonitorPreview>(GetClientSIZE(wnd), GetDpiForWindow(m_hWnd));

	HBITMAP bmp = nullptr;
	if (SUCCEEDED(_pMonPreview->GetUpdatedPreviewImage(_monitors.data(), (int)_monitors.size(), _iSelMonitor, &bmp)))
	{
		SetBitmap(wnd, bmp);
	}
}

void CSettingsDlgProc::_UpdateMonitorCheckboxes()
{
	if (!_chkPrimary || !_chkExtend) return;

	if (_iSelMonitor < 0 || _iSelMonitor >= (int)_monitors.size()) return;
	const MONITORENTRY& m = _monitors[_iSelMonitor];

	BOOL fPrimary = _iSelMonitor == _iDefMonitor;
	Button_SetCheck(_chkPrimary, fPrimary);
	Button_SetCheck(_chkExtend, m.fAttached);

	::EnableWindow(_chkPrimary, !fPrimary && m.fAttached);
	::EnableWindow(_chkExtend, !fPrimary && _iSelMonitor != _iDefMonitor);
}

void CSettingsDlgProc::_StackDetachedMonitors()
{
	LONG x = 0;
	for (size_t i = 0; i < _monitors.size(); ++i)
	{
		if (_monitors[i].fAttached) x = max(x, _monitors[i].rcDesktop.right);
	}

	for (size_t i = 0; i < _monitors.size(); ++i)
	{
		if (_monitors[i].fAttached) continue;

		LONG w = RECTWIDTH(_monitors[i].rcDesktop);
		LONG h = RECTHEIGHT(_monitors[i].rcDesktop);
		if (i < _arrResInfo.size() && !_arrResInfo[i].modes.empty())
		{
			const RESINFO& r = _arrResInfo[i].modes[_arrResInfo[i].selected];
			w = r.width;
			h = r.height;
		}

		_monitors[i].rcDesktop = { x, 0, x + w, h };
		x += w;
	}
}
