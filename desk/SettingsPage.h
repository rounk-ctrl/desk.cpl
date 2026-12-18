#pragma once
#include "pch.h"
#include "monprvw.h"

typedef struct
{
	DWORD width;
	DWORD height;
} RESINFO;

typedef struct
{
	DWORD width;
	DWORD height;
	DWORD freq;
	DWORD bpp;
} CURRENT_RESINFO;

struct MONITORRES
{
	std::vector<RESINFO> modes;
	std::vector<DWORD> bpps;
	CURRENT_RESINFO current;
	int selected = 0;
};

enum COLORMODES
{
	E4_BIT = 1 << 0,
	E8_BIT = 1 << 1,
	E16_BIT = 1 << 2,
	E24_BIT = 1 << 3,
	E32_BIT = 1 << 4,
};
DEFINE_ENUM_FLAG_OPERATORS(COLORMODES);

class CSettingsDlgProc
	: public WTL::CPropertyPageImpl<CSettingsDlgProc>
{
public:
	enum { IDD = IDD_SETTINGSDLG };
	CSettingsDlgProc();

	void OnPreviewClick(POINT pt);
	void OnPreviewDoubleClick(POINT pt);

private:
	BEGIN_MSG_MAP(CSettingsDlgProc)
		MESSAGE_HANDLER(WM_INITDIALOG, OnInitDialog)
		MESSAGE_HANDLER(WM_HSCROLL, OnHScroll)
		COMMAND_HANDLER(1800, CBN_SELCHANGE, OnMonitorChange)
		COMMAND_HANDLER(1806, BN_CLICKED, OnPrimaryClicked)
		COMMAND_HANDLER(1802, BN_CLICKED, OnAdvanced)
		COMMAND_HANDLER(1821, BN_CLICKED, OnTroubleshoot)
		COMMAND_HANDLER(1822, BN_CLICKED, OnIdentify)
		CHAIN_MSG_MAP(WTL::CPropertyPageImpl<CSettingsDlgProc>)
	END_MSG_MAP()

	BOOL OnInitDialog(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	LRESULT OnHScroll(UINT uMsg, WPARAM wParam, LPARAM lParam, BOOL& bHandled);
	BOOL OnMonitorChange(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
	BOOL OnPrimaryClicked(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
	BOOL OnTroubleshoot(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
	BOOL OnIdentify(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
	BOOL OnAdvanced(UINT code, UINT id, HWND hWnd, BOOL& bHandled);
	BOOL OnApply();


	void _GetDisplayMonitors();
	void _SelectCurrentMonitor();
	void _GetAllModes();
	void _SetTrackbarModes(int modenum);
	void _BuildColorList();
	void _UpdateColorPreview();
	void _LoadMonitorModes();
	int _FindModeIndex(const MONITORRES& mon, DWORD w, DWORD h);
	void _UpdateMonitorPreview();
	void _UpdateMonitorCheckboxes();
	void _StackDetachedMonitors();

	HWND _cmbMonitors;
	HWND _textDisplay;
	HWND _chkPrimary;
	HWND _chkExtend;
	HWND _mulMonPreview;
	HWND _monPreview;
	HWND _textCurrentRes;
	HWND _trackResolution;
	HWND _cmbColors;
	HWND _clrPreview;
	std::vector<MONITORRES> _arrResInfo;
	Microsoft::WRL::ComPtr<CMonitorPreview> _pMonPreview;
	std::vector<MONITORENTRY> _monitors;
	std::vector<MONITORENTRY> _savedMonitors;
	int _iSelMonitor = 0;
	int _iDefMonitor = -1;
};
