#include "pch.h"
#include "helper.h"
#include "desk.h"
#include "uxtheme.h"

VOID _TerminateProcess(PROCESS_INFORMATION& hp)
{
	if (hp.hProcess != nullptr)
	{
		TerminateProcess(hp.hProcess, 0);
		CloseHandle(hp.hThread);
		CloseHandle(hp.hProcess);
		hp.hProcess = nullptr;
		hp.hThread = nullptr;
	}
}

COLORREF GetDeskopColor()
{
	COLORREF clr;
	// colorref never has any alpha value, so a bogus value
	if (selectedTheme->newColor != 0xB0000000)
	{
		clr = selectedTheme->newColor;
	}
	else if (selectedTheme->useDesktopColor)
	{
		pDesktopWallpaper->GetBackgroundColor(&clr);
	}
	else
	{
		auto themeClass = std::make_unique<CTheme>(currentITheme);
		themeClass->GetBackgroundColor(&clr);
	}
	return clr;
}

static inline BOOL IsDotEntry(LPCWSTR name)
{
	return name[0] == L'.' && (name[1] == L'\0' || (name[1] == L'.' && name[2] == L'\0'));
}

void EnumDir(LPCWSTR directory, LPCWSTR* extensions, int cExtensions, std::vector<LPWSTR>& vec, BOOL fEnumChildDirs, LPCWSTR pszPattern)
{
	WCHAR path[MAX_PATH];
	StringCchPrintf(path, ARRAYSIZE(path), L"%s\\%s", directory, fEnumChildDirs ? L"*" : pszPattern);

	WIN32_FIND_DATAW data = { 0 };
	// FindExInfoBasic is faster?? according to msdn
	HANDLE hFind = FindFirstFileEx(path, FindExInfoBasic, &data, FindExSearchNameMatch, NULL, 0);
	if (hFind == INVALID_HANDLE_VALUE) return;

	do 
	{
		if (IsDotEntry(data.cFileName)) continue;

		WCHAR fullPath[MAX_PATH];

		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		{
			if (!fEnumChildDirs) continue;

			StringCchPrintf(fullPath, ARRAYSIZE(fullPath), L"%s\\%s", directory, data.cFileName);
			EnumDir(fullPath, extensions, cExtensions, vec, fEnumChildDirs, pszPattern);
			continue;
		}

		// look up the extension once, and only build the full path for files we keep
		LPCWSTR ext = PathFindExtension(data.cFileName);
		for (int i = 0; i < cExtensions; ++i)
		{
			if (StrCmpIW(ext, extensions[i]) == 0)
			{
				StringCchPrintf(fullPath, ARRAYSIZE(fullPath), L"%s\\%s", directory, data.cFileName);
				vec.push_back(_wcsdup(fullPath));
				break;
			}
		}
	} while (FindNextFileW(hFind, &data));
	FindClose(hFind);
}

void FreeBitmap(Gdiplus::Bitmap** bmp)
{
	if (*bmp)
	{
		delete *bmp;
		*bmp = nullptr;
	}
}

HRESULT DrawBitmapIfNotNull(Gdiplus::Bitmap* bmp, Gdiplus::Graphics* graph, Gdiplus::Rect rect)
{
	if (bmp != nullptr)
	{
		return graph->DrawImage(bmp, rect) == Gdiplus::Ok ? S_OK : E_FAIL;
	}
	return E_FAIL;
}

HTHEME OpenNcThemeData(LPVOID file, LPCWSTR pszClassList)
{
	return file ? OpenThemeDataFromFile(file, NULL, pszClassList, 0) : OpenThemeData(NULL, pszClassList);
}

NTSTATUS _OpenThemeSection(ACCESS_MASK mask, HANDLE* hSection)
{
	DWORD sessionId;
	ProcessIdToSessionId(GetCurrentProcessId(), &sessionId);

	WCHAR szNtSection[MAX_PATH];
	StringCchPrintf(szNtSection, ARRAYSIZE(szNtSection), L"\\Sessions\\%lu\\Windows\\ThemeSection", sessionId);

	UNICODE_STRING szNtString;
	RtlInitUnicodeString(&szNtString, szNtSection);

	OBJECT_ATTRIBUTES objAttributes;
	InitializeObjectAttributes(&objAttributes, &szNtString, OBJ_CASE_INSENSITIVE, NULL, NULL);

	return NtOpenSection(hSection, mask, &objAttributes);
}

// ugh
BOOL IsClassicThemeEnabled()
{
	if (GetThemeAppProperties() == 0)return TRUE;
	HANDLE hSection;
	_OpenThemeSection(READ_CONTROL, &hSection);

	DWORD neededSize = 0;
	GetKernelObjectSecurity(hSection, DACL_SECURITY_INFORMATION, nullptr, 0, &neededSize);
	PSECURITY_DESCRIPTOR pSD = (PSECURITY_DESCRIPTOR)LocalAlloc(LPTR, neededSize);
	GetKernelObjectSecurity(hSection, DACL_SECURITY_INFORMATION, pSD, neededSize, &neededSize);

	LPWSTR sddlString = nullptr;
	ConvertSecurityDescriptorToStringSecurityDescriptor(pSD, SDDL_REVISION, DACL_SECURITY_INFORMATION, &sddlString, nullptr);

	BOOL bRet = FALSE;
	if (StrStrI(sddlString, SDDL_CREATE_CHILD) == NULL)
	{
		bRet = TRUE;
	}

	LocalFree(pSD);
	LocalFree(sddlString);
	CloseHandle(hSection);
	return bRet;
}

wchar_t* strCut(wchar_t* s, const wchar_t* pattern)
{
	if (wchar_t* p = wcsstr(s, pattern))
	{
		wchar_t* q = p + lstrlen(pattern);
		while (*p++ = *q++);
	}
	return s;
}


__declspec(noinline) void ScaleNonClientMetrics(NONCLIENTMETRICS& ncm, int dpi)
{
	ncm.iScrollHeight = MulDiv(ncm.iScrollHeight, dpi, 96);
	ncm.iScrollWidth = MulDiv(ncm.iScrollWidth, dpi, 96);
	ncm.iCaptionHeight = MulDiv(ncm.iCaptionHeight, dpi, 96);
	ncm.iCaptionWidth = MulDiv(ncm.iCaptionWidth, dpi, 96);

	ScaleLogFont(ncm.lfCaptionFont, dpi);
	ncm.iSmCaptionHeight = MulDiv(ncm.iSmCaptionHeight, dpi, 96);
	ncm.iSmCaptionWidth = MulDiv(ncm.iSmCaptionWidth, dpi, 96);

	ScaleLogFont(ncm.lfSmCaptionFont, dpi);
	ncm.iMenuHeight = MulDiv(ncm.iMenuHeight, dpi, 96);
	ncm.iMenuWidth = MulDiv(ncm.iMenuWidth, dpi, 96);

	ScaleLogFont(ncm.lfMenuFont, dpi);
	ScaleLogFont(ncm.lfStatusFont, dpi);
	ScaleLogFont(ncm.lfMessageFont, dpi);
}

void UnScaleNonClientMetrics(NONCLIENTMETRICSW_2k& ncm, int dpi)
{
	ncm.iScrollHeight = MulDiv(ncm.iScrollHeight, 96, dpi);
	ncm.iScrollWidth = MulDiv(ncm.iScrollWidth, 96, dpi);
	ncm.iCaptionHeight = MulDiv(ncm.iCaptionHeight, 96, dpi);
	ncm.iCaptionWidth = MulDiv(ncm.iCaptionWidth, 96, dpi);
	ncm.lfCaptionFont.lfHeight = MulDiv(ncm.lfCaptionFont.lfHeight, 96, dpi);

	ncm.iSmCaptionHeight = MulDiv(ncm.iSmCaptionHeight, 96, dpi);
	ncm.iSmCaptionWidth = MulDiv(ncm.iSmCaptionWidth, 96, dpi);
	ncm.lfSmCaptionFont.lfHeight = MulDiv(ncm.lfSmCaptionFont.lfHeight, 96, dpi);

	ncm.iMenuHeight = MulDiv(ncm.iMenuHeight, 96, dpi);
	ncm.iMenuWidth = MulDiv(ncm.iMenuWidth, 96, dpi);

	ncm.lfMenuFont.lfHeight = MulDiv(ncm.lfMenuFont.lfHeight, 96, dpi);
	ncm.lfStatusFont.lfHeight = MulDiv(ncm.lfStatusFont.lfHeight, 96, dpi);
	ncm.lfMessageFont.lfHeight = MulDiv(ncm.lfMessageFont.lfHeight, 96, dpi);
}

void ScaleNonClientMetrics(NONCLIENTMETRICSW_2k& ncm, int dpi)
{
	ncm.iScrollHeight = MulDiv(ncm.iScrollHeight, dpi, 96);
	ncm.iScrollWidth = MulDiv(ncm.iScrollWidth, dpi, 96);
	ncm.iCaptionHeight = MulDiv(ncm.iCaptionHeight, dpi, 96);
	ncm.iCaptionWidth = MulDiv(ncm.iCaptionWidth, dpi, 96);

	ncm.iSmCaptionHeight = MulDiv(ncm.iSmCaptionHeight, dpi, 96);
	ncm.iSmCaptionWidth = MulDiv(ncm.iSmCaptionWidth, dpi, 96);

	ncm.iMenuHeight = MulDiv(ncm.iMenuHeight, dpi, 96);
	ncm.iMenuWidth = MulDiv(ncm.iMenuWidth, dpi, 96);
}

void ScaleLogFont(LOGFONT& lf, int dpi)
{
	lf.lfHeight = MulDiv(lf.lfHeight, dpi, 96);
}


HRESULT GetSolidBtnBmp(COLORREF clr, int dpi, SIZE size, HBITMAP* pbOut)
{
	int i = MulDiv(10, dpi, 96);
	Gdiplus::Bitmap bmp(size.cx - i, size.cy - i);
	Gdiplus::Graphics g(&bmp);
	Gdiplus::SolidBrush brush(Gdiplus::Color(SPLIT_COLORREF(clr)));
	g.FillRectangle(&brush, 0, 0, bmp.GetWidth(), bmp.GetHeight());

	return bmp.GetHBITMAP(Gdiplus::Color(0, 0, 0), pbOut) == Gdiplus::Ok ? S_OK : E_FAIL;
}

BOOL ColorPicker(COLORREF clr, HWND hWnd, CHOOSECOLOR* clrOut)
{
	static COLORREF acrCustClr[16];

	CHOOSECOLOR cc = { 0 };
	cc.lStructSize = sizeof(cc);
	cc.hwndOwner = hWnd;
	cc.lpCustColors = acrCustClr;
	cc.rgbResult = clr;
	cc.Flags = CC_RGBINIT | CC_FULLOPEN;

	BOOL out = ChooseColor(&cc);
	*clrOut = cc;
	return out;
}

// callee must free allocated SCHEMEDATA when done
void CreateBlankScheme()
{
	if (!selectedTheme->selectedScheme)
	{
		COLORREF rgb[MAX_COLORS];
		for (int i = 0; i < MAX_COLORS; ++i)
		{
			rgb[i] = GetSysColor(i);
		}

		NONCLIENTMETRICSW ncm = { sizeof(ncm) };
		SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, NULL, 96);

		NONCLIENTMETRICSW_2k ncm2k;
		memcpy(&ncm2k, &ncm, sizeof(ncm2k));

		LOGFONT lfIcon;
		SystemParametersInfoForDpi(SPI_GETICONTITLELOGFONT, sizeof(lfIcon), &lfIcon, NULL, 96);

		SCHEMEDATA* currentData = (SCHEMEDATA*)malloc(sizeof(SCHEMEDATA));
		if (currentData)
		{
			currentData->lfIconTitle = lfIcon;
			currentData->ncm = ncm2k;
			memcpy(currentData->rgb, rgb, sizeof(rgb));
			currentData->variant = 0x8;			// indicates custom theme
			currentData->dpiScaled = false;
			currentData->iPaddedBorderWidth = ncm.iPaddedBorderWidth;

			selectedTheme->selectedScheme = currentData;
		}
	}
	else
	{
		SCHEMEDATA* currentData = (SCHEMEDATA*)malloc(sizeof(SCHEMEDATA));
		*currentData = *selectedTheme->selectedScheme;
		currentData->variant = 0x8;		// indicates custom theme

		if (selectedTheme->selectedScheme->variant == 0x8)
		{
			free(selectedTheme->selectedScheme);
			selectedTheme->selectedScheme = NULL;
		}

		selectedTheme->selectedScheme = currentData;
	}
}

BOOL SelectVisualStyle(PCWSTR path, BOOL useCurrentVariant)
{
	if (!path || !*path) return FALSE;
	if (StrCmpI(path, selectedTheme->szMsstylePath.c_str()) == 0
		&& (!selectedTheme->szColorName.empty() && !selectedTheme->szSizeName.empty()
			|| StrCmpI(path, L"(classic)") == 0)) return TRUE;

	WCHAR color[MAX_PATH + 1] = {};
	WCHAR size[MAX_PATH + 1] = {};
	if (StrCmpI(path, L"(classic)") != 0)
	{
		WCHAR currentPath[MAX_PATH] = {};
		BOOL current = useCurrentVariant && SUCCEEDED(GetCurrentThemeName(currentPath,
			ARRAYSIZE(currentPath), color, ARRAYSIZE(color), size, ARRAYSIZE(size)))
			&& StrCmpI(currentPath, path) == 0;
		if (!current && (!GetThemeDefaults || FAILED(GetThemeDefaults(path,
			color, ARRAYSIZE(color), size, ARRAYSIZE(size))))) return FALSE;
		if (!*color || !*size) return FALSE;
	}
	selectedTheme->szMsstylePath = path;
	selectedTheme->szColorName = color;
	selectedTheme->szSizeName = size;
	return TRUE;
}

BOOL CreateThemedMetricsScheme(int dpi, void* pTheme)
{
	if (!pTheme) return FALSE;
	HTHEME hTheme = OpenNcThemeData(pTheme, L"Window");
	if (!hTheme) return FALSE;

	SCHEMEDATA* currentData = (SCHEMEDATA*)calloc(1, sizeof(SCHEMEDATA));
	if (!currentData)
	{
		CloseThemeData(hTheme);
		return FALSE;
	}
	currentData->variant = 0x8;
	if (selectedTheme->selectedScheme && selectedTheme->selectedScheme->variant == 0x8)
		free(selectedTheme->selectedScheme);
	selectedTheme->selectedScheme = currentData;


	if (currentITheme)
	{
		auto themeClass = std::make_unique<CTheme>(currentITheme);
		int fHighContrast = 0;
		LPWSTR curStyle = nullptr;
		if(SUCCEEDED(themeClass->GetHighContrast(&fHighContrast)) && fHighContrast
			&& SUCCEEDED(themeClass->get_VisualStyle(&curStyle)) && curStyle
			&& StrCmpI(curStyle, selectedTheme->szMsstylePath.c_str()) == 0)
		{
			for (int i = 0; i < MAX_COLORS; ++i)
			{
				COLORREF clr;
				if (SUCCEEDED(themeClass->GetColor(i, &clr)))
					selectedTheme->selectedScheme->rgb[i] = clr;
			}
		}
		else
		{
			for (int i = 0; i < MAX_COLORS; ++i)
			{
				selectedTheme->selectedScheme->rgb[i] = GetThemeSysColor(hTheme, i);
			}
		}
	}
	 
	GetThemeSysFont(hTheme, TMT_CAPTIONFONT, &selectedTheme->selectedScheme->ncm.lfCaptionFont);
	GetThemeSysFont(hTheme, TMT_SMALLCAPTIONFONT, &selectedTheme->selectedScheme->ncm.lfSmCaptionFont);
	GetThemeSysFont(hTheme, TMT_MENUFONT, &selectedTheme->selectedScheme->ncm.lfMenuFont);
	GetThemeSysFont(hTheme, TMT_STATUSFONT, &selectedTheme->selectedScheme->ncm.lfStatusFont);
	GetThemeSysFont(hTheme, TMT_MSGBOXFONT, &selectedTheme->selectedScheme->ncm.lfMessageFont);
	GetThemeSysFont(hTheme, TMT_ICONTITLEFONT, &selectedTheme->selectedScheme->lfIconTitle);

	selectedTheme->selectedScheme->ncm.iBorderWidth = GetThemeSysSize(hTheme, SM_CXBORDER);
	selectedTheme->selectedScheme->ncm.iScrollHeight = GetThemeSysSize(hTheme, SM_CXVSCROLL); // BUG BUG
	selectedTheme->selectedScheme->ncm.iScrollWidth = GetThemeSysSize(hTheme, SM_CXVSCROLL);
	selectedTheme->selectedScheme->ncm.iCaptionHeight = GetThemeSysSize(hTheme, SM_CYSIZE);
	selectedTheme->selectedScheme->ncm.iCaptionWidth = GetThemeSysSize(hTheme, SM_CXSIZE);
	selectedTheme->selectedScheme->ncm.iSmCaptionHeight = GetThemeSysSize(hTheme, SM_CYSMSIZE);
	selectedTheme->selectedScheme->ncm.iSmCaptionWidth = GetThemeSysSize(hTheme, SM_CXSMSIZE);
	selectedTheme->selectedScheme->ncm.iMenuHeight = GetThemeSysSize(hTheme, SM_CYMENUSIZE);
	selectedTheme->selectedScheme->ncm.iMenuWidth = GetThemeSysSize(hTheme, SM_CXMENUSIZE);

	UnScaleNonClientMetrics(selectedTheme->selectedScheme->ncm, dpi);
	selectedTheme->selectedScheme->lfIconTitle.lfHeight = MulDiv(selectedTheme->selectedScheme->lfIconTitle.lfHeight, 96, dpi);

	selectedTheme->selectedScheme->iPaddedBorderWidth = GetThemeSysSize(hTheme, SM_CXPADDEDBORDER);
	CloseThemeData(hTheme);
	return TRUE;
}

void SetBitmap(HWND hWnd, HBITMAP hBmp)
{
	HBITMAP hOld = Static_SetBitmap(hWnd, hBmp);
	DeleteBitmap(hBmp);
	DeleteBitmap(hOld);
}

void UpdateCustomTheme()
{
	WCHAR szCustomThemePath[MAX_PATH];
	ExpandEnvironmentStrings(L"%localappdata%\\Microsoft\\Windows\\Themes\\Custom.theme", szCustomThemePath, MAX_PATH);

	DeleteFile(szCustomThemePath);
	pThemeManager->Refresh();
}