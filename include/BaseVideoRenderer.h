#ifndef LR2_BASEVIDEORENDERER_H
#define LR2_BASEVIDEORENDERER_H

// The Microsoft DirectShow base classes behind the movie renderer of Play Movie.cpp, declared only as far as that class
// needs them (the game used the SDK's streams.h, which is not among the reference files). The functions themselves are
// library code (0x0049a4xx..0x004a2xxx) and are not part of this project.
// What the declaration rests on: the names, signatures and order of the virtual functions are the symbols of the vtables
// of CBaseVideoRenderer in the STRMBASE.LIB that comes with Visual C++ 6; the retail vtables 0x0053489c, 0x00534860,
// 0x0053484c, 0x00534828 and 0x00534814 have the same 49, 15, 5, 9 and 5 entries. The offsets of the bases are those
// at which 0x00499920 stores them. The data members are not used by the game: only their total size is given here.
#include <windows.h>
#include <dshow.h>

// mtype.h of the SDK's base classes; the functions are in its library (strmbase.lib).
void WINAPI CopyMediaType(AM_MEDIA_TYPE *target, const AM_MEDIA_TYPE *source);   // 0x004a2070
void WINAPI FreeMediaType(AM_MEDIA_TYPE &mt);                                    // 0x004a20d0

class CBasePin;
class CRefTime;

class CMediaType : public _AMMediaType {
public:
    const GUID *Type() const { return &majortype; }
    const GUID *Subtype() const { return &subtype; }
    const GUID *FormatType() const { return &formattype; }
    BYTE *Format() const { return pbFormat; }
};

struct INonDelegatingUnknown {
    virtual HRESULT __stdcall NonDelegatingQueryInterface(REFIID id, void **object) = 0;
    virtual ULONG   __stdcall NonDelegatingAddRef() = 0;
    virtual ULONG   __stdcall NonDelegatingRelease() = 0;
};

class CUnknown : public INonDelegatingUnknown {
public:
    virtual HRESULT __stdcall NonDelegatingQueryInterface(REFIID id, void **object);
    virtual ULONG   __stdcall NonDelegatingAddRef();
    virtual ULONG   __stdcall NonDelegatingRelease();
    virtual ~CUnknown();

private:
    IUnknown *m_owner;        // +0x04
    long      m_references;   // +0x08
};

class CBaseFilter : public CUnknown, public IBaseFilter, public IAMovieSetup {
public:
    virtual ~CBaseFilter();
    virtual HRESULT __stdcall QueryInterface(REFIID id, void **object);
    virtual ULONG   __stdcall AddRef();
    virtual ULONG   __stdcall Release();
    virtual HRESULT __stdcall GetClassID(CLSID *id);
    virtual HRESULT __stdcall Stop();
    virtual HRESULT __stdcall Pause();
    virtual HRESULT __stdcall Run(REFERENCE_TIME start);
    virtual HRESULT __stdcall GetState(DWORD timeout, FILTER_STATE *state);
    virtual HRESULT __stdcall SetSyncSource(IReferenceClock *clock);
    virtual HRESULT __stdcall GetSyncSource(IReferenceClock **clock);
    virtual HRESULT __stdcall EnumPins(IEnumPins **pins);
    virtual HRESULT __stdcall FindPin(LPCWSTR id, IPin **pin);
    virtual HRESULT __stdcall QueryFilterInfo(FILTER_INFO *info);
    virtual HRESULT __stdcall JoinFilterGraph(IFilterGraph *graph, LPCWSTR name);
    virtual HRESULT __stdcall QueryVendorInfo(LPWSTR *info);
    virtual HRESULT __stdcall Register();
    virtual HRESULT __stdcall Unregister();

    virtual HRESULT   StreamTime(CRefTime &time);          // slot  4
    virtual LONG      GetPinVersion();                     // slot  5
    virtual int       GetPinCount() = 0;                   // slot  6
    virtual CBasePin *GetPin(int index) = 0;               // slot  7
    virtual struct _AMOVIESETUP_FILTER *GetSetupData();    // slot  8

private:
    unsigned int m_filterData[15];                         // +0x14
};

class CBaseRenderer : public CBaseFilter {
public:
    virtual ~CBaseRenderer();
    virtual HRESULT __stdcall Stop();
    virtual HRESULT __stdcall Pause();
    virtual HRESULT __stdcall Run(REFERENCE_TIME start);
    virtual HRESULT __stdcall GetState(DWORD timeout, FILTER_STATE *state);
    virtual HRESULT __stdcall FindPin(LPCWSTR id, IPin **pin);
    virtual int       GetPinCount();
    virtual CBasePin *GetPin(int index);

    virtual HRESULT GetMediaPositionInterface(REFIID id, void **object);   // slot  9
    virtual HRESULT SourceThreadCanWait(BOOL canWait);                     // slot 10
    virtual HRESULT WaitForRenderTime();                                   // slot 11
    virtual HRESULT CompleteStateChange(FILTER_STATE oldState);            // slot 12
    virtual void    OnReceiveFirstSample(IMediaSample *sample);            // slot 13
    virtual void    OnRenderStart(IMediaSample *sample);                   // slot 14
    virtual void    OnRenderEnd(IMediaSample *sample);                     // slot 15
    virtual HRESULT OnStartStreaming();                                    // slot 16
    virtual HRESULT OnStopStreaming();                                     // slot 17
    virtual void    OnWaitStart();                                         // slot 18
    virtual void    OnWaitEnd();                                           // slot 19
    virtual void    PrepareRender();                                       // slot 20
    virtual BOOL    ScheduleSample(IMediaSample *sample);                  // slot 21
    virtual HRESULT GetSampleTimes(IMediaSample *sample, REFERENCE_TIME *start, REFERENCE_TIME *end);        // slot 22
    virtual HRESULT ShouldDrawSampleNow(IMediaSample *sample, REFERENCE_TIME *start, REFERENCE_TIME *end);   // slot 23
    virtual HRESULT SendEndOfStream();                                     // slot 24
    virtual HRESULT ResetEndOfStream();                                    // slot 25
    virtual HRESULT EndOfStream();                                         // slot 26
    virtual HRESULT CancelNotification();                                  // slot 27
    virtual HRESULT ClearPendingSample();                                  // slot 28
    virtual HRESULT Active();                                              // slot 29
    virtual HRESULT Inactive();                                            // slot 30
    virtual HRESULT StartStreaming();                                      // slot 31
    virtual HRESULT StopStreaming();                                       // slot 32
    virtual HRESULT BeginFlush();                                          // slot 33
    virtual HRESULT EndFlush();                                            // slot 34
    virtual HRESULT BreakConnect();                                        // slot 35
    virtual HRESULT SetMediaType(const CMediaType *type);                  // slot 36
    virtual HRESULT CompleteConnect(IPin *pin);                            // slot 37
    virtual HRESULT PrepareReceive(IMediaSample *sample);                  // slot 38
    virtual HRESULT Receive(IMediaSample *sample);                         // slot 39
    virtual BOOL    HaveCurrentSample();                                   // slot 40
    virtual IMediaSample *GetCurrentSample();                              // slot 41
    virtual HRESULT Render(IMediaSample *sample);                          // slot 42
    virtual HRESULT DoRenderSample(IMediaSample *sample) = 0;              // slot 43
    virtual HRESULT CheckMediaType(const CMediaType *type) = 0;            // slot 44

private:
    unsigned int m_rendererData[30];                       // +0x50
};

class CBaseVideoRenderer : public CBaseRenderer, public IQualProp, public IQualityControl {
public:
    CBaseVideoRenderer(REFCLSID id, char *name, IUnknown *owner, HRESULT *result);   // 0x0049d070
    virtual ~CBaseVideoRenderer();                                                   // 0x0049d130
    virtual HRESULT __stdcall NonDelegatingQueryInterface(REFIID id, void **object);
    virtual HRESULT __stdcall QueryInterface(REFIID id, void **object);
    virtual ULONG   __stdcall AddRef();
    virtual ULONG   __stdcall Release();
    virtual HRESULT __stdcall JoinFilterGraph(IFilterGraph *graph, LPCWSTR name);
    virtual HRESULT __stdcall SetSink(IQualityControl *sink);
    virtual HRESULT __stdcall Notify(IBaseFilter *self, Quality quality);
    virtual HRESULT __stdcall get_FramesDroppedInRenderer(int *frames);
    virtual HRESULT __stdcall get_FramesDrawn(int *frames);
    virtual HRESULT __stdcall get_AvgFrameRate(int *rate);
    virtual HRESULT __stdcall get_Jitter(int *jitter);
    virtual HRESULT __stdcall get_AvgSyncOffset(int *average);
    virtual HRESULT __stdcall get_DevSyncOffset(int *deviation);
    virtual void    OnRenderStart(IMediaSample *sample);
    virtual void    OnRenderEnd(IMediaSample *sample);
    virtual HRESULT OnStartStreaming();
    virtual HRESULT OnStopStreaming();
    virtual void    OnWaitStart();
    virtual void    OnWaitEnd();
    virtual BOOL    ScheduleSample(IMediaSample *sample);
    virtual HRESULT ShouldDrawSampleNow(IMediaSample *sample, REFERENCE_TIME *start, REFERENCE_TIME *end);

    virtual void    RecordFrameLateness(int late, int frame);              // slot 45
    virtual void    OnDirectRender(IMediaSample *sample);                  // slot 46
    virtual HRESULT ResetStreamingTimes();                                 // slot 47
    virtual HRESULT SendQuality(REFERENCE_TIME late, REFERENCE_TIME realStream);   // slot 48

private:
    REFERENCE_TIME m_videoData[15];                        // +0xd0  8 byte values: the class below has 0x278 bytes (0x00499605), not 0x274
};

#endif // LR2_BASEVIDEORENDERER_H
