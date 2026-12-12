#pragma once
#include "pch.h"

struct MONITORENTRY
{
	RECT rcDesktop;		// monitor rect in virtual desktop coords
	int  number;		// number drawn on the icon (1-based)
	BOOL fAttached;		// attached to desktop -> solid icon, otherwise dotted
	int  pendingW = 0;	// resolution picked on the trackbar but not applied yet, 0 = no change
	int  pendingH = 0;
};

MIDL_INTERFACE("F9D3DC81-7F35-46B0-95E0-158BEBE4B3AF")
IMonitorPreview : IUnknown
{
	STDMETHOD(GetPreviewImage)(HBITMAP* pbOut) = 0;
	STDMETHOD(GetUpdatedPreviewImage)(const MONITORENTRY* pEntries, int cEntries, int iSelected, HBITMAP* pbOut) = 0;
	STDMETHOD(HitTest)(POINT pt, int* piIndex) = 0;
};

class CMonitorPreview final :
	public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>
		, IMonitorPreview
	>
{
public:
	CMonitorPreview(SIZE const& sizePreview, int dpi);
	~CMonitorPreview() override;

	//~ Begin IMonitorPreview interface
	STDMETHODIMP GetPreviewImage(HBITMAP* pbOut);
	STDMETHODIMP GetUpdatedPreviewImage(const MONITORENTRY* pEntries, int cEntries, int iSelected, HBITMAP* pbOut);
	STDMETHODIMP HitTest(POINT pt, int* piIndex);
	//~ End IMonitorPreview interface

private:
	HRESULT _CalculateLayout();
	HRESULT _ComposePreview(HBITMAP* pbOut);
	void _ApplyPendingSizes();

	SIZE _sizePreview;
	int _dpiWindow;
	int _iSelected = -1;
	BOOL _fForceMulMon = FALSE;

	Gdiplus::Bitmap* _bmpMonitor = nullptr;
	Gdiplus::Rect _rcMonitor{};
	Gdiplus::Rect _rcMonitorInside{};
	SIZE _sizeCurrentRes{};

	std::vector<MONITORENTRY> _entries;
	std::vector<Gdiplus::Rect> _rcIcons;	// icon rects in preview coords, same order as _entries
};
