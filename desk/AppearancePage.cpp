/* ---------------------------------------------------------
* AppearancePage.cpp
*
* Responsible for the "Appearance" tab
*
------------------------------------------------------------*/

#include "pch.h"
#include "AppearanceDlgBox.h"
#include "AppearancePage.h"
#include "cscheme.h"
#include "desk.h"
#include "EffectsDlg.h"
#include "helper.h"
#include "uxtheme.h"

using namespace Gdiplus;
using namespace Microsoft::WRL;
using namespace Microsoft::WRL::Details;

#define HAS_NORMAL 0x1
#define HAS_LARGE 0x2
#define HAS_EXTRA_LARGE 0x4
#define CUSTOM_SCHEME 0x8

static void SelectVariantItem(HWND combo, const std::vector<std::wstring>& names,
	std::wstring& selected, PCWSTR path, BOOL sizeVariant)
{
	if (std::find(names.begin(), names.end(), selected) == names.end())
	{
		WCHAR color[MAX_PATH + 1] = {};
		WCHAR size[MAX_PATH + 1] = {};
		if (GetThemeDefaults && SUCCEEDED(GetThemeDefaults(path,
			color, ARRAYSIZE(color), size, ARRAYSIZE(size))))
			selected = sizeVariant ? size : color;
		if (std::find(names.begin(), names.end(), selected) == names.end())
			selected = names.empty() ? L"" : names.front();
	}
	for (int i = 0; i < ComboBox_GetCount(combo); ++i)
	{
		auto index = (size_t)ComboBox_GetItemData(combo, i);
		if (index < names.size() && names[index] == selected)
		{
			ComboBox_SetCurSel(combo, i);
			return;
		}
	}
	ComboBox_SetCurSel(combo, -1);
}

BOOL CAppearanceDlgProc::OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
#ifdef VISTA
	fVistaList = TRUE;
#endif

	hPreviewWnd = GetDlgItem(1110);
	hThemesCombobox = GetDlgItem(1111);
	hColorCombobox = GetDlgItem(1114);
	hSizeCombobox = GetDlgItem(1116);
	size = GetClientSIZE(hPreviewWnd);

	if (!currentITheme)
	{
		int cur;
		pThemeManager->GetCurrentTheme(&cur);
		pThemeManager->GetTheme(cur, &currentITheme);

		SelectVisualStyle(L"(classic)", NULL,NULL);
		if (!IsClassicThemeEnabled())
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

			SelectVisualStyle(path, color, size, TRUE);
		}
	}

	WCHAR msstyledir[MAX_PATH];
	ExpandEnvironmentStrings(L"%windir%\\Resources\\Themes", msstyledir, MAX_PATH);
	LPCWSTR extensions[] = { L".msstyles" };
	EnumDir(msstyledir, extensions, ARRAYSIZE(extensions), msstyle, TRUE);

	_FilterHiddenThemes();

	HKEY key;
	RegOpenKeyEx(HKEY_CURRENT_USER, L"Control Panel\\Appearance\\Schemes", 0, KEY_READ, &key);
	if (!key) return FALSE;

	RegQueryInfoKey(key, 0, 0, 0, 0, 0, 0, &mapSize, 0, 0, 0, 0);
	schemeMap = (SCHEMEDATA*)malloc(mapSize * sizeof(SCHEMEDATA));

	LSTATUS staus = ERROR_SUCCESS;
	for (DWORD i = 0; i <= mapSize; ++i)
	{
		if (staus != ERROR_SUCCESS) break;

		WCHAR value[256];
		DWORD dwType;
		DWORD dwSize = ARRAYSIZE(value);
		staus = RegEnumValue(key, i, value, &dwSize, 0, &dwType, NULL, NULL);
		if (dwType == REG_BINARY)
		{
			FillSchemeDataMap(value, i);
		}
	}
	RegCloseKey(key);

	for (LPCWSTR style : msstyle)
	{
		WCHAR name[MAX_PATH] = { 0 };
		HRESULT hr = GetThemeDocumentationProperty(style, SZ_THDOCPROP_DISPLAYNAME, name, ARRAYSIZE(name));

		int index = 0;
		LPWSTR thing = NULL;
		if (SUCCEEDED(hr) && name[0] != L'\0')
		{
			thing = name;
		}
		else if (PathFileExists(style))
		{
			thing = PathFindFileName(style);
		}
		else continue;

#ifdef VISTA
		index = ListBox_AddString(hColorCombobox, thing);
		ListBox_SetItemData(hColorCombobox, index, (LPARAM)style);
#else
		index = ComboBox_AddString(hThemesCombobox, thing);
		ComboBox_SetItemData(hThemesCombobox, index, (LPARAM)style);
#endif
	}

	// add classic style
	int index = ComboBox_AddString(hThemesCombobox, CString(MAKEINTRESOURCE(2003)));
	ComboBox_SetItemData(hThemesCombobox, index, L"(classic)");
	msstyle.push_back((LPWSTR)L"(classic)");

	int selindex = _FindCurrentIndex();
	if (selindex != -1)
	{
#ifdef VISTA
		ListBox_SetCurSel(hColorCombobox, selindex);
		_UpdateColorBox((LPWSTR)L"(classic)");
#else
		ComboBox_SetCurSel(hThemesCombobox, selindex);
		LPWSTR data = (LPWSTR)ComboBox_GetItemData(hThemesCombobox, selindex);
		_UpdateColorBox(data);
		_UpdateFontBox(data);
#endif
	}


	HBITMAP ebmp;
	pWndPreview = Make<CWindowPreview>(size, wnd, (int)ARRAYSIZE(wnd), PAGETYPE::PT_APPEARANCE, nullptr, GetDpiForWindow(m_hWnd));
	pWndPreview->GetPreviewImage(&ebmp);
	SetBitmap(hPreviewWnd, ebmp);

	return 0;
}

BOOL CAppearanceDlgProc::OnDestroy(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled)
{
	pWndPreview = nullptr;
	return 0;
}

BOOL CAppearanceDlgProc::OnAdvanced(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	COLORREF prevColor = selectedTheme->newColor;

	CAppearanceDlgBox dlg;
	int ret = (int)dlg.DoModal();

	void* theme = LoadThemeFromFilePath(selectedTheme->szMsstylePath.c_str(),
		selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str());
	if (!theme && selectedTheme->szMsstylePath != L"(classic)")
	{
		themePreviewValid = FALSE;
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
		return 0;
	}

	if (ret == 1)
	{
		if (fVistaList)
		{
			if (selectedTheme->szMsstylePath != L"(classic)")
			{
				if (!CreateThemedMetricsScheme(GetDpiForWindow(m_hWnd), theme))
				{
					CloseThemeFile(theme);
					themePreviewValid = FALSE;
					ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
					return 0;
				}
				if (selectedTheme->selectedScheme)
					selectedTheme->selectedScheme->rgb[COLOR_BACKGROUND] =
					(selectedTheme->newColor != 0xB0000000) ? selectedTheme->newColor : GetDeskopColor();
			}
			else
			{
				ULONG_PTR data = (ULONG_PTR)ListBox_GetItemData(hColorCombobox, ListBox_GetCurSel(hColorCombobox));
				selectedTheme->selectedScheme = (data >= (ULONG_PTR)schemeMap && data < (ULONG_PTR)(schemeMap + mapSize)) ? (SCHEMEDATA*)data : NULL;
			}
		}
		else
		{
			selectedTheme->newColor = prevColor;
			if (selectedTheme->selectedScheme)
			{
				if (selectedTheme->selectedScheme->variant == CUSTOM_SCHEME)
				{
					free(selectedTheme->selectedScheme);
					selectedTheme->selectedScheme = NULL;
					selectedTheme->fThemePgMsstyleUpdate = true;
				}

				int i = ComboBox_GetCurSel(hThemesCombobox);
				if (i != -1)
				{
					LPWSTR data = (LPWSTR)ComboBox_GetItemData(hThemesCombobox, i);
					if (StrCmpI(data, L"(classic)") != 0)
					{
						if (!CreateThemedMetricsScheme(GetDpiForWindow(m_hWnd), theme))
						{
							CloseThemeFile(theme);
							themePreviewValid = FALSE;
							ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
							return 0;
						}
						if (selectedTheme->selectedScheme)
						{
							selectedTheme->selectedScheme->rgb[COLOR_BACKGROUND] =
								(selectedTheme->newColor != 0xB0000000) ? selectedTheme->newColor : GetDeskopColor();
						}
					}
					else
					{
						_UpdateFontBox(data);
					}
				}
			}
		}
	}
	else
	{
		selectedTheme->fThemePgMsstyleUpdate = true;
		SetModified(TRUE);
	}

	HBITMAP ebmp = nullptr;
	themePreviewValid = SUCCEEDED(pWndPreview->GetUpdatedPreviewImage(wnd, theme, &ebmp, UPDATE_SOLIDCLR | UPDATE_WINDOW));
	if (themePreviewValid) SetBitmap(hPreviewWnd, ebmp);
	return 0;
}

BOOL CAppearanceDlgProc::OnEffects(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	CEffectsDlg dlg;
	dlg.DoModal();
	return 0;
}

BOOL CAppearanceDlgProc::OnThemeListChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	int i = ListBox_GetCurSel(hColorCombobox);
	if (i == LB_ERR) return 0;

	LPARAM data = ListBox_GetItemData(hColorCombobox, i);
	BOOL isClassic = !data || (data >= (LPARAM)schemeMap && data < (LPARAM)(schemeMap + mapSize));

	if (isClassic)
	{
		SelectVisualStyle(L"(classic)", NULL, NULL);
		if (selectedTheme->selectedScheme && selectedTheme->selectedScheme->variant == CUSTOM_SCHEME)
			free(selectedTheme->selectedScheme);
		selectedTheme->selectedScheme = (SCHEMEDATA*)data;
	}
	else
	{
		LPWSTR style = (LPWSTR)data;
		if (!SelectVisualStyle(style, NULL,NULL))
		{
			ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
			return 0;
		}
	}

	selectedTheme->customMsstyleSelection = true;
	selectedTheme->fThemePgMsstyleUpdate = true;
	selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
	_UpdateThemePreview(TRUE);
	SetModified(TRUE);
	return 0;
}

BOOL CAppearanceDlgProc::_UpdateThemePreview(BOOL bUseMsstyleColor)
{
	BOOL classic = selectedTheme->szMsstylePath == L"(classic)";
	HANDLE theme = nullptr;
	if (!classic)
	{
		if (selectedTheme->szColorName.empty() || selectedTheme->szSizeName.empty()) goto failed;
		theme = LoadThemeFromFilePath(selectedTheme->szMsstylePath.c_str(),
			selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str());
		if (!theme || !CreateThemedMetricsScheme(GetDpiForWindow(m_hWnd), theme))
		{
			CloseThemeFile(theme);
			goto failed;
		}

		if (selectedTheme->selectedScheme)
		{
			if (bUseMsstyleColor)
			{
				selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
			}
			else
			{
				selectedTheme->selectedScheme->rgb[COLOR_BACKGROUND] =
					(selectedTheme->newColor != 0xB0000000) ? selectedTheme->newColor : GetDeskopColor();
			}
		}
	}
	else if (bUseMsstyleColor && selectedTheme->selectedScheme)
	{
		selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
	}
	{
		HBITMAP bitmap = nullptr;
		HRESULT hr = pWndPreview->GetUpdatedPreviewImage(wnd, theme, &bitmap, UPDATE_SOLIDCLR | UPDATE_WINDOW);
		if (FAILED(hr)) goto failed;
		SetBitmap(hPreviewWnd, bitmap);
	}
	themePreviewValid = TRUE;
	return TRUE;

failed:
	themePreviewValid = FALSE;
	ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
	return FALSE;
}

BOOL CAppearanceDlgProc::OnComboboxChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	int i = ComboBox_GetCurSel(hThemesCombobox);
	if (i == CB_ERR) return 0;
	LPWSTR data = (LPWSTR)ComboBox_GetItemData(hThemesCombobox, i);
	if (!SelectVisualStyle(data, NULL,NULL))
	{
		ComboBox_SetCurSel(hThemesCombobox, _FindCurrentIndex());
		ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3013), MAKEINTRESOURCE(3012), MB_OK | MB_ICONERROR);
		return 0;
	}
	themeSelected = TRUE;
	_UpdateColorBox(data);
	_UpdateFontBox(data);
	selectedTheme->fThemePgMsstyleUpdate = true;
	selectedTheme->customMsstyleSelection = true;
	selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
	_UpdateThemePreview(TRUE);
	SetModified(TRUE);
	return 0;
}

BOOL CAppearanceDlgProc::OnClrComboboxChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
#ifdef VISTA
	return OnThemeListChange(code, id, hWnd, bHandled);
#endif

	int i = ComboBox_GetCurSel(hColorCombobox);
	if (i == CB_ERR) return 0;
	if (selectedTheme->szMsstylePath != L"(classic)")
	{
		auto index = (size_t)ComboBox_GetItemData(hColorCombobox, i);
		if (index >= colorNames.size()) return 0;
		selectedTheme->szColorName = colorNames[index];
	}
	_UpdateFontBox(const_cast<LPWSTR>(selectedTheme->szMsstylePath.c_str()));
	selectedTheme->fThemePgMsstyleUpdate = true;
	selectedTheme->customMsstyleSelection = true;
	selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
	_UpdateThemePreview(TRUE);
	SetModified(TRUE);
	return 0;
}

BOOL CAppearanceDlgProc::OnFontComboboxChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled)
{
	int i = ComboBox_GetCurSel(hSizeCombobox);
	if (i == CB_ERR) return 0;
	if (selectedTheme->szMsstylePath == L"(classic)")
	{
		SCHEMEDATA* data = (SCHEMEDATA*)ComboBox_GetItemData(hSizeCombobox, i);
		if (selectedTheme->selectedScheme && selectedTheme->selectedScheme->variant == CUSTOM_SCHEME)
			free(selectedTheme->selectedScheme);
		selectedTheme->selectedScheme = data;
		selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);
	}
	else
	{
		auto index = (size_t)ComboBox_GetItemData(hSizeCombobox, i);
		if (index >= sizeNames.size()) return 0;
		selectedTheme->szSizeName = sizeNames[index];
	}
	selectedTheme->fThemePgMsstyleUpdate = true;
	selectedTheme->customMsstyleSelection = true;
	_UpdateThemePreview(TRUE);
	SetModified(TRUE);
	return 0;
}

BOOL CAppearanceDlgProc::OnSetActive()
{
	_TerminateProcess(pi);

	UINT flags = UPDATE_NONE;
	if (selectedTheme->newColor != 0xB0000000) flags |= UPDATE_SOLIDCLR;

	if (selectedTheme->fMsstyleChanged)
	{
		flags |= UPDATE_WINDOW;
		for (int i = 0; i < ComboBox_GetCount(hThemesCombobox); ++i)
		{
			LPWSTR data = (LPWSTR)ComboBox_GetItemData(hThemesCombobox, i);
			if (StrCmpI(selectedTheme->szMsstylePath.c_str(), data) == 0)
			{
				ComboBox_SetCurSel(hThemesCombobox, i);
				_UpdateColorBox(data);
				_UpdateFontBox(data);
				break;
			}
		}
		selectedTheme->fMsstyleChanged = false;
	}
	if (flags != UPDATE_NONE)
	{
		if (flags & UPDATE_WINDOW) _UpdateThemePreview();
		else
		{
			HBITMAP ebmp = nullptr;
			if (SUCCEEDED(pWndPreview->GetUpdatedPreviewImage(wnd, nullptr, &ebmp, flags)))
				SetBitmap(hPreviewWnd, ebmp);
		}
	}

	return 0;
}

BOOL CAppearanceDlgProc::OnApply()
{
	if (!selectedTheme->fThemePgMsstyleUpdate)
		return 0;

	if (selectedTheme->szMsstylePath != L"(classic)")
	{
		if (!themePreviewValid || selectedTheme->szColorName.empty() || selectedTheme->szSizeName.empty()
			|| !SetSystemVisualStyle || FAILED(SetSystemVisualStyle(selectedTheme->szMsstylePath.c_str(),
				selectedTheme->szColorName.c_str(), selectedTheme->szSizeName.c_str(), AT_NONE)))
		{
			ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3001), MAKEINTRESOURCE(3000), MB_OK | MB_ICONERROR);
			return PSNRET_INVALID_NOCHANGEPAGE;
		}
	}

	if (selectedTheme->selectedScheme)
	{
		int elements[29] = { 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28 };
		if (!SetSysColors(29, elements, selectedTheme->selectedScheme->rgb))
		{
			ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3001), MAKEINTRESOURCE(3000), MB_OK | MB_ICONERROR);
			return PSNRET_INVALID_NOCHANGEPAGE;
		}

		NONCLIENTMETRICS ncm;
		memcpy(&ncm, &selectedTheme->selectedScheme->ncm, sizeof(NONCLIENTMETRICSW_2k));
		ncm.cbSize = sizeof(ncm);
		ncm.iPaddedBorderWidth = MulDiv(selectedTheme->selectedScheme->iPaddedBorderWidth, cs_dpi, 96);

		LOGFONT lfIcon = selectedTheme->selectedScheme->lfIconTitle;

		// bruhhh
		if (!selectedTheme->selectedScheme->dpiScaled)
		{
			ScaleNonClientMetrics(ncm, GetDpiForWindow(m_hWnd));
		}
		else
		{
			// scale the fonts
			ScaleLogFont(ncm.lfCaptionFont, GetDpiForWindow(m_hWnd));
			ScaleLogFont(ncm.lfSmCaptionFont, GetDpiForWindow(m_hWnd));
			ScaleLogFont(ncm.lfMenuFont, GetDpiForWindow(m_hWnd));
			ScaleLogFont(ncm.lfStatusFont, GetDpiForWindow(m_hWnd));
			ScaleLogFont(ncm.lfMessageFont, GetDpiForWindow(m_hWnd));
		}
		ScaleLogFont(lfIcon, GetDpiForWindow(m_hWnd));
		if (!SystemParametersInfo(SPI_SETICONTITLELOGFONT, sizeof(LOGFONT), (PVOID)&lfIcon, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)
			|| !SystemParametersInfo(SPI_SETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICSW), (PVOID)&ncm, SPIF_UPDATEINIFILE | SPIF_SENDCHANGE))
		{
			ShellMessageBox(g_hinst, m_hWnd, MAKEINTRESOURCE(3001), MAKEINTRESOURCE(3000), MB_OK | MB_ICONERROR);
			return PSNRET_INVALID_NOCHANGEPAGE;
		}

		// delete temp scheme on combobox change
	}

	selectedTheme->customMsstyleSelection = false;
	pThemeManager->UpdateCustomTheme();
	return 0;
}

void CAppearanceDlgProc::_UpdateColorBox(LPWSTR data)
{
	ComboBox_ResetContent(hColorCombobox);
	colorNames.clear();
	if (lstrcmp(data, L"(classic)") == 0)
	{
		for (ULONG j = 0; j < mapSize; j++)
		{
			schemeMap[j].schemeMapIndex = j;

#ifdef VISTA
			int index = ListBox_AddString(hColorCombobox, schemeMap[j].name);
			ListBox_SetItemData(hColorCombobox, index, &schemeMap[j]);
#else
			int index = ComboBox_AddString(hColorCombobox, schemeMap[j].name);
			ComboBox_SetItemData(hColorCombobox, index, &schemeMap[j]);
#endif
		}
		_FixColorBox();
	}
	else
	{
		_THEMENAMEINFO name = {};
		for (DWORD i = 0; EnumThemeColors && SUCCEEDED(EnumThemeColors(data, nullptr, i, &name)); ++i)
		{
			int index = ComboBox_AddString(hColorCombobox, *name.szDisplayName ? name.szDisplayName : name.szName);
			if (index == CB_ERR || index == CB_ERRSPACE) continue;
			ComboBox_SetItemData(hColorCombobox, index, colorNames.size());
			colorNames.emplace_back(name.szName);
		}
		SelectVariantItem(hColorCombobox, colorNames, selectedTheme->szColorName, data, FALSE);
		return;
	}

	// todo: detect classic scheme
	int index = -1;
	if (lstrcmp(data, L"(classic)") == 0)
	{
		for (ULONG i = 0; i < mapSize; ++i)
		{
			BOOL isSame = 1;
			//wprintf(L"scheme %d----%s\n", i, schemeMap[i].name);
			for (ULONG j = 0; j < MAX_COLORS; j++)
			{
				if (!isSame) break;
				if (GetRValue(GetSysColor(j)) != GetRValue(schemeMap[i].rgb[j])
					|| GetGValue(GetSysColor(j)) != GetGValue(schemeMap[i].rgb[j])
					|| GetBValue(GetSysColor(j)) != GetBValue(schemeMap[i].rgb[j]))
				{
					isSame = 0;
				}
			}
			WCHAR* szSearch = schemeMap[i].name;

			if (wcsstr(szSearch, L"(large)"))
			{
				if (index != -1) isSame = 0;
				else szSearch = strCut(szSearch, L" (large)");
			}
			if (wcsstr(szSearch, L"(extra large)"))
			{
				if (index != -1) isSame = 0;
				else szSearch = strCut(szSearch, L" (extra large)");
			}

			if (isSame)
			{
				index = ComboBox_FindString(hColorCombobox, -1, szSearch);
				//printf("\n\n\nSAME index: %d\n\n\n", index);
			}
		}
		if (index == -1)
		{
			int ij = ComboBox_InsertString(hColorCombobox, 0, L"(current)");
			ComboBox_SetItemData(hColorCombobox, ij, NULL);
			index += 1;
		}
		ComboBox_SetCurSel(hColorCombobox, index);

		if (selectedTheme->selectedScheme)
		{
			if (selectedTheme->selectedScheme->variant == CUSTOM_SCHEME)
			{
				free(selectedTheme->selectedScheme);
				selectedTheme->selectedScheme = NULL;
			}
		}
		selectedTheme->selectedScheme = (SCHEMEDATA*)ComboBox_GetItemData(hColorCombobox, index);
	}
	ComboBox_SetCurSel(hColorCombobox, index);
}

void CAppearanceDlgProc::_UpdateFontBox(LPWSTR data)
{
	ComboBox_ResetContent(hSizeCombobox);
	sizeNames.clear();
	if (lstrcmp(data, L"(classic)") == 0)
	{
		int index = ComboBox_GetCurSel(hColorCombobox);
		SCHEMEDATA* data = (SCHEMEDATA*)ComboBox_GetItemData(hColorCombobox, index);
		if (selectedTheme->selectedScheme && selectedTheme->selectedScheme->variant == CUSTOM_SCHEME)
			free(selectedTheme->selectedScheme);
		selectedTheme->selectedScheme = data;
		//selectedTheme->newColor = NcGetSysColor(COLOR_BACKGROUND);

		if (data)
		{
			if (data->variant & HAS_NORMAL)
			{
				int i = ComboBox_AddString(hSizeCombobox, CString(MAKEINTRESOURCE(2019)));
				ComboBox_SetItemData(hSizeCombobox, i, &schemeMap[data->schemeMapIndex]);
			}
			if (data->variant & HAS_EXTRA_LARGE)
			{
				int i = ComboBox_AddString(hSizeCombobox, CString(MAKEINTRESOURCE(2021)));
				ComboBox_SetItemData(hSizeCombobox, i, &schemeMap[data->schemeMapIndex + 1]);
			}
			if (data->variant & HAS_LARGE)
			{
				int i = ComboBox_AddString(hSizeCombobox, CString(MAKEINTRESOURCE(2020)));
				ComboBox_SetItemData(hSizeCombobox, i, &schemeMap[data->schemeMapIndex + 2]);
			}
		}
		else
		{
			ComboBox_AddString(hSizeCombobox, CString(MAKEINTRESOURCE(2019)));
		}
	}
	else
	{
		_THEMENAMEINFO name = {};
		for (DWORD i = 0; EnumThemeSize && !selectedTheme->szColorName.empty()
			&& SUCCEEDED(EnumThemeSize(data, selectedTheme->szColorName.c_str(), i, &name)); ++i)
		{
			int index = ComboBox_AddString(hSizeCombobox, *name.szDisplayName ? name.szDisplayName : name.szName);
			if (index == CB_ERR || index == CB_ERRSPACE) continue;
			ComboBox_SetItemData(hSizeCombobox, index, sizeNames.size());
			sizeNames.emplace_back(name.szName);
		}
		SelectVariantItem(hSizeCombobox, sizeNames, selectedTheme->szSizeName, data, TRUE);
		return;
	}
	ComboBox_SetCurSel(hSizeCombobox, 0);
}

// rewrite this function
void CAppearanceDlgProc::_FixColorBox()
{
	// dont know any better way
	// note: they are in alphabetical order in the combobox
	for (int i = 0; ; ++i)
	{
		if (i >= ComboBox_GetCount(hColorCombobox)) break;

		int size = ComboBox_GetLBTextLen(hColorCombobox, i);
		WCHAR* value = new WCHAR[size + 1];
		ComboBox_GetLBText(hColorCombobox, i, value);

		SCHEMEDATA* data = (SCHEMEDATA*)ComboBox_GetItemData(hColorCombobox, i);

		// check variants
		DWORD flags = HAS_NORMAL;
		data->variant = flags;
		LPCWSTR variants[] = { L" (large)", L" (extra large)" };
		for (int j = 0; j < ARRAYSIZE(variants); ++j)
		{
			size_t totalSize = lstrlen(value) + lstrlen(variants[j]) + 1;
			LPWSTR dest = new WCHAR[totalSize];
			dest[0] = L'\0';

			StringCchCat(dest, totalSize, value);
			StringCchCat(dest, totalSize, variants[j]);

			int index = ComboBox_FindString(hColorCombobox, i, dest);
			if (index != CB_ERR)
			{
				ComboBox_DeleteString(hColorCombobox, index);
				if (j == 0) flags = flags | HAS_LARGE;
				if (j == 1) flags = flags | HAS_EXTRA_LARGE;

				// set info
				data->variant = flags;
			}
			delete[] dest;
		}

		// case where normal variant doesnt exist (Pumpkin (large))
		flags = 0;
		for (int j = 0; j < ARRAYSIZE(variants); ++j)
		{
			if (StrStrI(value, variants[j]) != NULL)
			{
				if (j == 0) flags = flags | HAS_LARGE;
				if (j == 1) flags = flags | HAS_EXTRA_LARGE;

				*StrStrI(value, variants[j]) = L'\0';

				SCHEMEDATA* data = (SCHEMEDATA*)ComboBox_GetItemData(hColorCombobox, i);
				data->variant = flags;

				ComboBox_DeleteString(hColorCombobox, i);
				int index = ComboBox_AddString(hColorCombobox, value);
				ComboBox_SetItemData(hColorCombobox, index, data);
			}
		}

		delete[] value;
	}
}

int CAppearanceDlgProc::_FindCurrentIndex()
{
	int count = ComboBox_GetCount(hThemesCombobox);
	if (fVistaList) count = ListBox_GetCount(hColorCombobox);

	for (int i = 0; i < count; ++i)
	{
		LPWSTR data = (LPWSTR)ComboBox_GetItemData(hThemesCombobox, i);
		if (fVistaList) data = (LPWSTR)ListBox_GetItemData(hColorCombobox, i);

		if (data && StrCmpI(data, selectedTheme->szMsstylePath.c_str()) == 0) return i;
	}
	return CB_ERR;
}

void CAppearanceDlgProc::_FilterHiddenThemes()
{
	DWORD cbData = 0;
	DWORD type = 0;

	LONG status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
		L"HideMsstyles", RRF_RT_REG_MULTI_SZ, &type, nullptr, &cbData);
	if (status != ERROR_SUCCESS) return;

	wchar_t* buffer = (wchar_t*)malloc(cbData);
	status = RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Control Panel\\Cpls\\desk.cpl",
		L"HideMsstyles", RRF_RT_REG_MULTI_SZ, &type, buffer, &cbData);

	wchar_t* ptr = buffer;
	while (*ptr)
	{
		int len = lstrlen(ptr) + 1;
		wchar_t* str = (wchar_t*)malloc(sizeof(wchar_t) * len);
		StringCchPrintf(str, len, L"%s", ptr);

		WCHAR path[MAX_PATH];
		ExpandEnvironmentStrings(str, path, MAX_PATH);

		msstyle.erase(
			std::remove_if(msstyle.begin(), msstyle.end(),
				[&](LPWSTR& lstr)
				{
					return StrCmpI(lstr, path) == 0;
				})
			, msstyle.end());

		ptr += len;
		free(str);
	}
}


VOID CAppearanceDlgProc::FillSchemeDataMap(LPCWSTR theme, int index)
{
	BYTE* value;
	DWORD dwSize;
	HRESULT hr = RegGetValue(HKEY_CURRENT_USER, L"Control Panel\\Appearance\\Schemes", theme, RRF_RT_REG_BINARY, NULL, NULL, &dwSize);

	value = (BYTE*)malloc(dwSize);
	hr = RegGetValue(HKEY_CURRENT_USER, L"Control Panel\\Appearance\\Schemes", theme, RRF_RT_REG_BINARY, NULL, value, &dwSize);

	SCHEMEDATA data = {};
	data.version = READ_AT(DWORD, value, 0);
	data.ncm = READ_AT(NONCLIENTMETRICSW_2k, value, 4);
	data.lfIconTitle = READ_AT(LOGFONTW, value, 504);
	int start = 596;
	for (int i = 0; i < MAX_COLORS; i++)
	{
		data.rgb[i] = READ_AT(COLORREF, value, start + (4 * i));
	}

	if (wcsstr(theme, L"@"))
	{
		WCHAR buffer[256];
		HRESULT hr = SHLoadIndirectString(theme, buffer, ARRAYSIZE(buffer), NULL);

		lstrcpy(data.name, SUCCEEDED(hr) ? buffer : theme);
	}
	else
	{
		lstrcpy(data.name, theme);
	}
	schemeMap[index] = data;

	free(value);
}
