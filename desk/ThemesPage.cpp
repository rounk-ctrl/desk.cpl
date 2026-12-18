/* ---------------------------------------------------------
* ThemesPage.cpp
* 
* Responsible for the "Themes" tab
* 
------------------------------------------------------------*/

#include "pch.h"
#include "desk.h"
#include "helper.h"
#include "theme.h"
#include "ThemesPage.h"
#include "uxtheme.h"
#include "cscheme.h"
using namespace Microsoft::WRL;
using namespace Microsoft::WRL::Details;

BOOL CThemeDlgProc::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	// store HWNDs
	hCombobox = GetDlgItem(1101);
	hPreview = GetDlgItem(1103);
	size = GetClientSIZE(hPreview);

	int count = 0;

	// add all themes to combobox
	pThemeManager->GetThemeCount(&count);
	for (int i = 0; i < count; ++i)
	{
		ComPtr<IUnknown> pTheme;
		pThemeManager->GetTheme(i, &pTheme);
		auto themeClass = std::make_unique<CTheme>(pTheme.Get());

		LPWSTR str = nullptr;
		themeClass->get_DisplayName(&str);

		LPWSTR pstr = nullptr;
		themeClass->GetPath(0, &pstr);

		int ind = ComboBox_AddString(hCombobox, str);
		ComboBox_SetItemData(hCombobox, ind, pstr);
	}
	
#ifndef VISTA
	int onlineIdx = ComboBox_AddString(hCombobox, CString(MAKEINTRESOURCE(2015)));
	ComboBox_SetItemData(hCombobox, onlineIdx, THEME_ITEM_ONLINE);
#endif 
	int browseIdx = ComboBox_AddString(hCombobox, CString(MAKEINTRESOURCE(2010)));
	ComboBox_SetItemData(hCombobox, browseIdx, THEME_ITEM_BROWSE);

	// select current theme in combobox
	int currThem = 0;
	pThemeManager->GetCurrentTheme(&currThem);
	ComboBox_SetCurSel(hCombobox, currThem);
	m_nPrevThemeSel = currThem;

	LPARAM itemData = ComboBox_GetItemData(hCombobox, currThem);
	::EnableWindow(GetDlgItem(1108), IsCustomTheme((LPWSTR)itemData));

	pThemeManager->GetTheme(currThem, &currentITheme);

	// update THEMEINFO before setting bitmap for now
	WCHAR ws[MAX_PATH] = { 0 };
	SystemParametersInfo(SPI_GETDESKWALLPAPER, MAX_PATH, ws, 0);
	UpdateThemeInfo(ws);

	if (selectedTheme->szMsstylePath.empty())
	{
		if (IsClassicThemeEnabled()) SelectVisualStyle(L"(classic)", NULL, NULL);
		else
		{
			auto themeClass = std::make_unique<CTheme>(currentITheme);
			LPWSTR path = nullptr;
			themeClass->get_VisualStyle(&path);

			LPWSTR themePath = nullptr;
			themeClass->GetPath(0, &themePath);

			WCHAR color[50] = { 0 };
			WCHAR size[50] = { 0 };
			GetPrivateProfileString(L"VisualStyles", L"ColorStyle", L"", color, ARRAYSIZE(color), themePath);
			GetPrivateProfileString(L"VisualStyles", L"Size", L"", size, ARRAYSIZE(size), themePath);

			if (!SelectVisualStyle(path, color, size, TRUE)) return FALSE;
		}
	}

	HANDLE theme = LoadThemeFromFilePath(selectedTheme->szMsstylePath.c_str(),
		selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str());
	if (!theme && selectedTheme->szMsstylePath != L"(classic)")
	{
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
		return FALSE;
	}
	pWndPreview = Make<CWindowPreview>(size, wnd, (int)ARRAYSIZE(wnd), PAGETYPE::PT_THEMES, theme, GetDpiForWindow(m_hWnd));

	HBITMAP bmp;
	pWndPreview->GetPreviewImage(&bmp);
	SetBitmap(hPreview, bmp);

	return 0;
}

BOOL CThemeDlgProc::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	pWndPreview = nullptr;
	return 0;
}

BOOL CThemeDlgProc::OnThemeComboboxChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	int index = ComboBox_GetCurSel(hCombobox);
	if (index == CB_ERR)
		return 0;

	LPARAM itemData = ComboBox_GetItemData(hCombobox, index);
	if (itemData == THEME_ITEM_ONLINE)
	{
		ComboBox_SetCurSel(hCombobox, m_nPrevThemeSel);
		OpenMoreThemesOnline();
		return 0;
	}
	else if (itemData == THEME_ITEM_BROWSE)
	{
		OpenBrowse();
		return 0;
	}
	else
	{
		::EnableWindow(GetDlgItem(1108), IsCustomTheme((LPWSTR)itemData));
	}

	m_nPrevThemeSel = index;

	currentITheme->Release();
	pThemeManager->GetTheme(index, &currentITheme);

	LPWSTR ws = NULL;
	auto themeClass = std::make_unique<CTheme>(currentITheme);
	themeClass->get_background(&ws);

	LPWSTR path = nullptr;
	themeClass->get_VisualStyle(&path);

	LPWSTR themePath = nullptr;
	themeClass->GetPath(0, &themePath);

	WCHAR color[50] = { 0 };
	WCHAR size[50] = { 0 };
	GetPrivateProfileString(L"VisualStyles", L"ColorStyle", L"NormalColor", color, ARRAYSIZE(color), themePath);
	GetPrivateProfileString(L"VisualStyles", L"Size", L"NormalSize", size, ARRAYSIZE(size), themePath);

	if (!SelectVisualStyle(PathFileExists(path) ? path : L"(classic)", color, size))
	{
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
		return 0;
	}

	HANDLE theme = LoadThemeFromFilePath(selectedTheme->szMsstylePath.c_str(),
		selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str());
	if (selectedTheme->szMsstylePath != L"(classic)"
		&& (!theme || !CreateThemedMetricsScheme(GetDpiForWindow(m_hWnd), theme)))
	{
		CloseThemeFile(theme);
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
		return 0;
	}
	selectedTheme->fMsstyleChanged = true;
	m_bThemeChanged = true;
	UpdateThemeInfo(ws);
	themeSelected = TRUE;

	// set the preview bitmap to the static control
	HBITMAP ebmp = nullptr;
	pWndPreview->GetUpdatedPreviewImage(wnd, theme, &ebmp, UPDATE_ALL);
	SetBitmap(hPreview, ebmp);

	SetModified(TRUE);
	return 0;
}

BOOL CThemeDlgProc::OnThemeRefreshComplete(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	if (lParam != 1)
	{
		bHandled = FALSE;
		return 0;
	}

	pThemeManager->RefreshComplete();
	ReloadThemeList();
	return 0;
}

BOOL CThemeDlgProc::OnDelete(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	int index = ComboBox_GetCurSel(hCombobox);
	LPWSTR pszPath = (LPWSTR)ComboBox_GetItemData(hCombobox, index);
	pThemeManager->DeleteTheme(pszPath);

	ComboBox_DeleteString(hCombobox, index);
	ComboBox_SetCurSel(hCombobox, 0);

	BOOL b;
	OnThemeComboboxChange(0, 0, 0, b);
	return 0;
}

BOOL CThemeDlgProc::OnSave(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	LPWSTR szTheme = (LPWSTR)ComboBox_GetItemData(hCombobox, ComboBox_GetCurSel(hCombobox));

	WCHAR szDestPath[MAX_PATH] = { 0 };
	LoadString(g_hinst, 2032, szDestPath, MAX_PATH);

	WCHAR szFilter[MAX_PATH] = { 0 };
	LoadString(g_hinst, 2033, szFilter, MAX_PATH);

	OPENFILENAMEW ofn = { 0 };
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = m_hWnd;
	ofn.lpstrFilter = szFilter;
	ofn.nFilterIndex = 1;
	ofn.lpstrFile = szDestPath;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrDefExt = L"theme";
	ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;

	if (GetSaveFileName(&ofn))
	{
		LPWSTR themeName = StrDup(PathFindFileName(ofn.lpstrFile));
		PathRemoveExtension(themeName);

		CopyFile(szTheme, ofn.lpstrFile, FALSE);

		WritePrivateProfileString(L"Theme", L"DisplayName", themeName, ofn.lpstrFile);
		WritePrivateProfileString(L"Theme", L"ThemeId", NULL, ofn.lpstrFile);

		if (selectedTheme->customWallpaperSelection)
		{
			WritePrivateProfileString(L"Control Panel\\Desktop", L"Wallpaper", selectedTheme->wallpaperPath.c_str(), ofn.lpstrFile);
		}

		if (selectedTheme->posChanged != -1)
		{
			BOOL tile = selectedTheme->posChanged == DWPOS_TILE;
			int mode = 0;

			switch (selectedTheme->posChanged)
			{
				case DWPOS_CENTER:
				case DWPOS_TILE: 
					mode = 0;
					break;
				case DWPOS_STRETCH:
					mode = 2;
					break;
				case DWPOS_FIT:
					mode = 6;
					break;
				case DWPOS_FILL:
					mode = 10;
					break;
				case DWPOS_SPAN:
					mode = 22;
					break;
			}

			WritePrivateProfileString(L"Control Panel\\Desktop", L"TileWallpaper", std::to_wstring(tile).c_str(), ofn.lpstrFile);
			WritePrivateProfileString(L"Control Panel\\Desktop", L"WallpaperStyle", std::to_wstring(mode).c_str(), ofn.lpstrFile);
		}
		if (selectedTheme->customMsstyleSelection)
		{
			WritePrivateProfileString(L"VisualStyles", L"Path", selectedTheme->szMsstylePath.c_str(), ofn.lpstrFile);
			WritePrivateProfileString(L"VisualStyles", L"ColorStyle", selectedTheme->szColorName.c_str(), ofn.lpstrFile);
			WritePrivateProfileString(L"VisualStyles", L"Size", selectedTheme->szSizeName.c_str(), ofn.lpstrFile);
		}

		// copy to localappdata to make it visible to thememanager
		PWSTR localAppData = nullptr;
		SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData);

		WCHAR szLocalTheme[MAX_PATH] = { 0 };
		StringCchPrintfW(szLocalTheme, MAX_PATH, L"%s\\Microsoft\\Windows\\Themes\\%s.theme", localAppData, themeName);
		CoTaskMemFree(localAppData);

		CopyFile(ofn.lpstrFile, szLocalTheme, FALSE);
		pThemeManager->Refresh();
		ReloadThemeList(szLocalTheme);
		::EnableWindow(GetDlgItem(1108), IsCustomTheme((LPWSTR)szLocalTheme));
	}

	return 0;
}

BOOL CThemeDlgProc::OnApply()
{
	if (!m_bThemeChanged)
		return 0;

	// default apply flag, when applied in windows (ignore nothing)
	ULONG apply_flags = 0;
	int index = ComboBox_GetCurSel(hCombobox);

	if (selectedTheme->customWallpaperSelection)
		apply_flags |= THEMETOOL_APPLY_FLAG_IGNORE_BACKGROUND;

	if (selectedTheme->newColor != 0xB0000000)
		apply_flags |= THEMETOOL_APPLY_FLAG_IGNORE_COLOR;

	// apply metrics
	if (!selectedTheme->customMsstyleSelection)
	{
		SetSystemVisualStyle(selectedTheme->szMsstylePath.c_str(),
			selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str(), AT_SET_METRICS);
	}

	if (FAILED(pThemeManager->SetCurrentTheme(m_hWnd, index, TRUE, apply_flags, 0)))
	{
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3001), MAKEINTRESOURCE(3000), MB_OK | MB_ICONERROR);
		return PSNRET_INVALID_NOCHANGEPAGE;
	}

	m_bThemeChanged = false;
	selectedTheme->fMsstyleChanged = false;
	ReloadThemeList();
	SetModified(FALSE);
	return 0;
}

BOOL CThemeDlgProc::OnSetActive()
{
	selectionPicker = true;
	if (selectedTheme->customWallpaperSelection 
		|| selectedTheme->newColor != 0xB0000000 
		|| selectedTheme->posChanged != -1 
		|| selectedTheme->updateWallThemesPg)
	{
		// set the preview bitmap to the static control
		HBITMAP ebmp;
		pWndPreview->GetUpdatedPreviewImage(wnd, nullptr, &ebmp, UPDATE_WALLPAPER | UPDATE_SOLIDCLR);
		SetBitmap(hPreview, ebmp);

		if (selectedTheme->updateWallThemesPg)
		{
			pThemeManager->RefreshAsync(m_hWnd, WM_THEME_REFRESH_DONE);
		}
		selectedTheme->updateWallThemesPg = false;
	}
	if (selectedTheme->fMsstyleChanged || selectedTheme->fThemePgMsstyleUpdate)
	{
		HANDLE theme = LoadThemeFromFilePath(selectedTheme->szMsstylePath.c_str(),
			selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str());
		if (!theme && selectedTheme->szMsstylePath != L"(classic)")
		{
			ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
			return 0;
		}

		HBITMAP ebmp = nullptr;
		bool bRefreshThemes = selectedTheme->fThemePgMsstyleUpdate && !m_bThemeChanged;
		if (SUCCEEDED(pWndPreview->GetUpdatedPreviewImage(wnd, theme, &ebmp, UPDATE_WINDOW)))
		{
			SetBitmap(hPreview, ebmp);
			selectedTheme->fThemePgMsstyleUpdate = false;
		}

		if (bRefreshThemes) pThemeManager->RefreshAsync(m_hWnd, WM_THEME_REFRESH_DONE);
	}

	_TerminateProcess(pi);
	return 0;
}

void CThemeDlgProc::ReloadThemeList(LPWSTR customTheme)
{
	ComboBox_ResetContent(hCombobox);

	int currThem = -1;
	int count = 0;
	pThemeManager->GetThemeCount(&count);
	for (int i = 0; i < count; ++i)
	{
		ComPtr<IUnknown> pTheme;
		pThemeManager->GetTheme(i, &pTheme);
		auto themeClass = std::make_unique<CTheme>(pTheme.Get());

		LPWSTR str = nullptr;
		themeClass->get_DisplayName(&str);

		LPWSTR pstr = nullptr;
		themeClass->GetPath(0, &pstr);

		int ind = ComboBox_AddString(hCombobox, str);
		ComboBox_SetItemData(hCombobox, ind, pstr);

		if (customTheme && StrCmpI(pstr, customTheme) == 0) currThem = ind;
	}

	int onlineIdx = ComboBox_AddString(hCombobox, CString(MAKEINTRESOURCE(2015)));
	ComboBox_SetItemData(hCombobox, onlineIdx, THEME_ITEM_ONLINE);


	if (currThem == -1) pThemeManager->GetCurrentTheme(&currThem);
	ComboBox_SetCurSel(hCombobox, currThem);
	m_nPrevThemeSel = currThem;

	if (currentITheme)
	{
		currentITheme->Release();
		currentITheme = nullptr;
	}
	pThemeManager->GetTheme(currThem, &currentITheme);
}

// set relevant info accordng to this page
// if u select a new theme, the settings set by background page
// becomes irrelevant, overwrite them
void CThemeDlgProc::UpdateThemeInfo(LPWSTR ws)
{
	// update THEMEINFO
	if (lstrlen(ws) == 0 || PathFileExists(ws) == FALSE)
	{
		// no wallpaper applied
		selectedTheme->wallpaperPath = L"";
		selectedTheme->wallpaperType = WT_NOWALL;
	}
	else
	{
		BOOL isEn = FALSE;
		auto themeClass = std::make_unique<CTheme>(currentITheme);
		themeClass->IsSlideshowEnabled(&isEn);
		if (isEn)
		{
			selectedTheme->wallpaperType = WT_SLIDESHOW;
			selectedTheme->fSlideshowSelection = true;

		}
		else
		{
			selectedTheme->wallpaperType = WT_PICTURE;
		}

		// wndprvw uses this to display the preview
		selectedTheme->wallpaperPath = ws;
	}

	// common properties
	selectedTheme->newColor = 0xB0000000;
	selectedTheme->customWallpaperSelection = false;
	selectedTheme->posChanged = -1;
	selectedTheme->useDesktopColor = false;
	selectedTheme->fThemePgMsstyleUpdate = false;
	selectedTheme->customMsstyleSelection = false;
}

void CThemeDlgProc::OpenMoreThemesOnline()
{
	DWORD cbData = 0;
	DWORD type = 0;
	WCHAR path[MAX_PATH] = L"https://support.microsoft.com/windows/desktop-themes-94880287-6046-1d35-6d2f-35dee759701e";

	LONG status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
		L"MoreThemesUrl", RRF_RT_REG_SZ, &type, nullptr, &cbData);
	if (status == ERROR_SUCCESS)
	{
		wchar_t* buffer = (wchar_t*)malloc(cbData);
		status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
			L"MoreThemesUrl", RRF_RT_REG_SZ, &type, buffer, &cbData);

		if (status == ERROR_SUCCESS && buffer)
		{
			lstrcpy(path, buffer);
			free(buffer);
		}
	}
	ShellExecute(m_hWnd, L"open", path, nullptr, nullptr, SW_SHOWNORMAL);
}

void CThemeDlgProc::OpenBrowse()
{
	WCHAR szFilter[MAX_PATH] = { 0 };
	LoadString(g_hinst, 2033, szFilter, MAX_PATH);

	wchar_t szFile[MAX_PATH];
	OPENFILENAME ofn = { sizeof(ofn) };
	ofn.hwndOwner = m_hWnd;
	ofn.lpstrFile = szFile;
	ofn.lpstrFile[0] = '\0';
	ofn.nMaxFile = sizeof(szFile);
	ofn.lpstrFilter = szFilter;
	ofn.nFilterIndex = 1;
	ofn.lpstrFileTitle = NULL;
	ofn.nMaxFileTitle = 0;
	ofn.lpstrInitialDir = NULL;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

	if (GetOpenFileName(&ofn) == TRUE)
	{
		LPWSTR themeName = StrDup(PathFindFileName(ofn.lpstrFile));
		PathRemoveExtension(themeName);

		// copy to localappdata to make it visible to thememanager
		PWSTR localAppData = nullptr;
		SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData);

		WCHAR szLocalTheme[MAX_PATH] = { 0 };
		StringCchPrintfW(szLocalTheme, MAX_PATH, L"%s\\Microsoft\\Windows\\Themes\\%s.theme", localAppData, themeName);
		CoTaskMemFree(localAppData);

		CopyFile(ofn.lpstrFile, szLocalTheme,FALSE);
		pThemeManager->Refresh();
		ReloadThemeList(szLocalTheme);
		::EnableWindow(GetDlgItem(1108), IsCustomTheme((LPWSTR)szLocalTheme));

		BOOL f;
		OnThemeComboboxChange(0, 0, 0, f);
	}
	else
	{
		ComboBox_SetCurSel(hCombobox, m_nPrevThemeSel);
	}
}

bool CThemeDlgProc::IsCustomTheme(LPWSTR pszPath)
{
	WCHAR szPath[MAX_PATH];
	PWSTR localAppData;
	WCHAR szLocalPath[MAX_PATH];

	bool bRet = false;

	SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &localAppData);
	StringCchPrintfW(szLocalPath, MAX_PATH, L"%s%s", localAppData, L"\\Microsoft\\Windows\\Themes");

	if (pszPath
		&& (int)StringCchCopy(szPath, MAX_PATH, pszPath) >= 0
		&& PathRemoveFileSpec(szPath))
	{
		bRet = CompareStringOrdinal(szPath, -1, szLocalPath, -1, 1) == 2;

		if (!bRet)
		{
			PathRemoveFileSpec(szPath);
			bRet = CompareStringOrdinal(szPath, -1, szLocalPath, -1, 1) == 2;
		}
	}
	return bRet;
}
