#include "pch.h"
#include "theme.h"
#include "ThemesPage.h"
#include "BackgroundPage.h"
#include "ScreensaverPage.h"
#include "AppearancePage.h"
#include "SettingsPage.h"
#include "desk.h"
#include "helper.h"
#include "uxtheme.h"
#include "fms.h"
//#include "todo.h"

HINSTANCE g_hinst;
HINSTANCE g_hThemeUI;
IThemeManager2* pThemeManager = NULL;
IDesktopWallpaper* pDesktopWallpaper = NULL;
ULONG_PTR gdiplusToken;

IUnknown* currentITheme;
THEMEINFO* selectedTheme = new THEMEINFO();
BOOL selectionPicker;
PROCESS_INFORMATION pi;
FONTINFO* fontInfo = new FONTINFO();
BOOL themeSelected = FALSE;

const IID IID_IThemeManager2 = { 0xc1e8c83e, 0x845d, 0x4d95, {0x81, 0xdb, 0xe2, 0x83, 0xfd, 0xff, 0xc0, 0x00} };


int CALLBACK DeskCallback(HWND hwnd, UINT msg, LPARAM) {
	if (msg == PSCB_INITIALIZED)
	{
#ifndef VISTA
		HFONT font = CreateFont(MulDiv(-11, GetDpiForWindow(hwnd), 96), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0, L"MS Sans Serif");

		HWND hwndTab = PropSheet_GetTabControl(hwnd);
		HWND hwndOK = GetDlgItem(hwnd, IDOK);
		HWND hwndCancel = GetDlgItem(hwnd, IDCANCEL);
		HWND hwndApply = GetDlgItem(hwnd, 0x3021);

		SendMessageW(hwndTab, WM_SETFONT, (WPARAM)font, TRUE);
		SendMessageW(hwndOK, WM_SETFONT, (WPARAM)font, TRUE);
		SendMessageW(hwndCancel, WM_SETFONT, (WPARAM)font, TRUE);
		SendMessageW(hwndApply, WM_SETFONT, (WPARAM)font, TRUE);
#endif
	}
	return 0;
}

void FillFontList(void*)
{
	// init fms
	InitFms();

	// fill list
	GetFilteredFontFamilies(&fontInfo->cFontList, &fontInfo->ppFontList);
}

void PropertySheetMoment(LPWSTR lpCmdLine)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

	Gdiplus::GdiplusStartupInput gdiplusStartupInput;
	Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

	HRESULT hr = CoCreateInstance(CLSID_ThemeManager2, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pThemeManager));
	pThemeManager->Init(ThemeInitNoFlags);

	hr = CoCreateInstance(CLSID_DesktopWallpaper, NULL, CLSCTX_ALL, IID_PPV_ARGS(&pDesktopWallpaper));

#ifndef NDEBUG
	AllocConsole();
	FILE* pFile;
	freopen_s(&pFile, "CONOUT$", "w", stdout);
#endif

	printf("Hello world!\n");
	g_hThemeUI = LoadLibraryEx(L"themeui.dll", NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32);

	// initialize theme manager
	InitUxtheme();

	// cache the font list
	_beginthread(FillFontList, 0, NULL);

	//_beginthread(BrowserThread, 0, 0);

	// init invisible owner window
	HWND owner = CreateWindowExW(
		0,
		L"STATIC",
		L"",
		WS_POPUP | WS_CAPTION,
		50, 50, 0, 0,
		NULL,
		NULL,
		GetModuleHandle(NULL),
		NULL
	);
	
	// init property sheet
	WTL::CPropertySheet sheet(L"Display Properties");
	sheet.m_psh.pfnCallback = DeskCallback;

	CThemeDlgProc themedlg;
	CBackgroundDlgProc backgrounddlg;
	CScrSaverDlgProc screensaverdlg;
	CAppearanceDlgProc appearancedlg;
	CSettingsDlgProc settingsdlg;

#ifndef VISTA
	sheet.AddPage(themedlg);
	sheet.AddPage(backgrounddlg);
	sheet.AddPage(screensaverdlg);
	sheet.AddPage(appearancedlg);
	sheet.AddPage(settingsdlg);
#endif

	if (lpCmdLine)
	{
		int index = _wtoi(lpCmdLine) + 1;
		if (index > 4 || index < 0) index = 4;
#ifndef VISTA
		sheet.SetActivePage(index);
#else
		LPCPROPSHEETPAGE array[5] = {themedlg, backgrounddlg, screensaverdlg, appearancedlg, settingsdlg};
		sheet.AddPage(array[index]);
#endif
	}
#ifdef VISTA
	else
	{
		sheet.AddPage(settingsdlg);
	}
#endif

	//show
	INT_PTR ret = sheet.DoModal(owner);
	DestroyWindow(owner);

	if (ret == ID_PSREBOOTSYSTEM)
	{
		RestartDialog(NULL, L"", EWX_REBOOT);
	}

	// cleanup
	Gdiplus::GdiplusShutdown(gdiplusToken);
	pThemeManager->Release();
	pDesktopWallpaper->Release();
	if (currentITheme) currentITheme->Release();
	free(selectedTheme);
	_TerminateProcess(pi);
}

extern "C" LONG APIENTRY CPlApplet(
	HWND hwndCPL,			// handle of Control Panel window
	UINT uMsg,				// message
	LONG_PTR lParam1,       // first message parameter
	LONG_PTR lParam2        // second message parameter
)
{
	LPCPLINFO lpCPlInfo;
	LONG retCode = 0;

	switch (uMsg)
	{
	case CPL_INIT:
		return TRUE;

	case CPL_GETCOUNT:
		return 1L;

	case CPL_INQUIRE:
		lpCPlInfo = (LPCPLINFO)lParam2;
		lpCPlInfo->idIcon = IDI_ICON1;
		lpCPlInfo->idName = IDS_THEMESCPL;
		lpCPlInfo->idInfo = IDS_THEMESDESC;
		return (LONG)TRUE;

	case CPL_DBLCLK:
		lParam2 = 0L;
		// fall through
	case CPL_STARTWPARMS:
		PropertySheetMoment((LPWSTR)lParam2);
		return (LONG)TRUE;
	}
	return retCode;
}
