// Copyright (c) 2013 The Chromium Embedded Framework Authors. All rights
// reserved. Use of this source code is governed by a BSD-style license that
// can be found in the LICENSE file.

#ifndef CEF_TESTS_CEFSIMPLE_SIMPLE_HANDLER_H_
#define CEF_TESTS_CEFSIMPLE_SIMPLE_HANDLER_H_

#include "include/cef_client.h"
#include "include/cef_download_handler.h"
#include "include/cef_permission_handler.h"
#include "include/cef_context_menu_handler.h"

#include <functional>
#include <list>
#include <unordered_map>
#include <mutex>
#include <thread>

#include "webview_cookieVisitor.h"

#if defined(_WIN32)
#define FLUTTER_PLUGIN_EXPORT __declspec(dllexport)
#else
#define FLUTTER_PLUGIN_EXPORT __attribute__((visibility("default")))
#endif

struct browser_info{
    CefRefPtr<CefBrowser> browser;
    // Flutter logical pixels, unrounded: logical x render scale must give
    // back the widget's whole physical size at fractional scales.
    double width = 1;
    double height = 1;
    float dpi = 1.0;
    bool is_dragging = false;
    CefRect prev_ime_position = CefRect();
    bool is_ime_commit = false;
    // Focus the host requested (via setClientFocus) and whether it has been
    // re-asserted after the first rendered frame. With external_begin_frame the
    // browser isn't input/focus-ready until frames flow, so a SetFocus issued
    // right after creation is lost; we re-apply it once the first frame lands.
    bool wants_focus = false;
    bool focus_reasserted = false;
    // Pending touch-selection quick menu; run by quickMenuAction().
    CefRefPtr<CefRunQuickMenuCallback> quick_menu_callback;
    // The <select>-style popup widget, which windowless CEF paints separately
    // (PET_POPUP) for the host to draw over the view. View coordinates (DIP).
    bool popup_visible = false;
    CefRect popup_rect;
};

namespace webview_cef {
bool externalBeginFrameEnabled();
}  // namespace webview_cef

class WebviewHandler : public CefClient,
public CefDisplayHandler,
public CefLifeSpanHandler,
public CefFocusHandler,
public CefLoadHandler,
public CefRenderHandler,
public CefDownloadHandler,
public CefContextMenuHandler,
public CefPermissionHandler{
public:
    //Paint callback (software off-screen rendering)
    std::function<void(int browserId, const void* buffer, int32_t width, int32_t height)> onPaintCallback;
    //Accelerated paint callback (GPU shared texture). On Windows |sharedHandle|
    //is the OnAcceleratedPaint shared-texture HANDLE; |format| is a
    //cef_color_type_t. Only fired when shared textures are enabled.
    std::function<void(int browserId, const void* sharedHandle, int32_t width, int32_t height, int32_t format)> onAcceleratedPaintCallback;
#if defined(OS_LINUX)
    std::function<void(int browserId, const CefAcceleratedPaintInfo &info, const CefRenderHandler::RectList &dirtyRects, int32_t width, int32_t height)> onAcceleratedPaintInfoCallback;
    // PET_POPUP frames; |width|/|height| are the popup's buffer size in pixels.
    std::function<void(int browserId, const CefAcceleratedPaintInfo &info, const CefRenderHandler::RectList &dirtyRects, int32_t width, int32_t height)> onAcceleratedPopupPaintCallback;
#endif
    // Popup shown/moved (|visible| true, |rect| in view DIP) or hidden.
    std::function<void(int browserId, bool visible, const CefRect &rect)> onPopupChanged;
    //cef message event
    std::function<void(int browserId, std::string url)> onUrlChangedEvent;
    std::function<void(int browserId, std::string title)> onTitleChangedEvent;
    std::function<void(int browserId, int type)>onCursorChangedEvent;
    std::function<void(int browserId, std::string text)> onTooltipEvent;
    std::function<void(int browserId, int level, std::string message, std::string source, int line)>onConsoleMessageEvent;
    // |inputHint| is the keyboard hint of the focused field ("url", "email",
    // "phone", "number", "multiline" or "text"); empty when not editable.
    std::function<void(int browserId, bool editable, std::string inputHint)> onFocusedNodeChangeMessage;
    std::function<void(int browserId, int32_t x, int32_t y, int32_t height)> onImeCompositionRangeChangedMessage;
    //touch selection: quick menu shown (visible) over the selection rect, or hidden
    std::function<void(int browserId, bool visible, int32_t x, int32_t y, int32_t width, int32_t height, int flags)> onQuickMenuEvent;
    //touch selection: partial handle state; only the fields named in |flags| are set
    std::function<void(int browserId, int handleId, int flags, bool enabled, int orientation, int32_t x, int32_t y, float alpha)> onTouchHandleEvent;
    //webpage message
    std::function<void(std::string, std::string, std::string, int browserId, std::string)> onJavaScriptChannelMessage;
    std::function<void(int browserId, std::string url)> onLoadStart;
    std::function<void(int browserId, std::string url)> onLoadEnd;
    std::function<void(int browserId, int errorCode, std::string errorText, std::string failedUrl, bool isMainFrame)> onLoadErrorEvent;
    //download message
    std::function<void(int browserId, uint32_t downloadId, std::string url, std::string suggestedName, std::string contentDisposition, std::string mimeType, int64_t totalBytes)> onBeforeDownloadEvent;
    std::function<void(int browserId, uint32_t downloadId, std::string url, std::string fullPath, int64_t receivedBytes, int64_t totalBytes, int64_t currentSpeed, int percentComplete, bool isInProgress, bool isComplete, bool isCanceled, bool isInterrupted, int interruptReason)> onDownloadUpdatedEvent;
    //permission message
    // |isMedia| true: |permissions| is a cef_media_access_permission_types_t
    // mask (getUserMedia / getDisplayMedia), answered with respondMediaAccess.
    // |isMedia| false: |permissions| is a cef_permission_request_types_t mask
    // (geolocation, notifications, clipboard, ...), answered with
    // respondPermissionPrompt.
    std::function<void(int browserId, uint64_t requestId, bool isMedia, std::string origin, uint32_t permissions)> onPermissionRequestEvent;
    // A pending request went away without an answer (navigation, tab closed).
    std::function<void(int browserId, uint64_t requestId, bool isMedia)> onPermissionDismissedEvent;
    
    explicit WebviewHandler();
    ~WebviewHandler();
    
    // CefClient methods:
    virtual CefRefPtr<CefDisplayHandler> GetDisplayHandler() override {
        return static_cast<CefDisplayHandler*>(this);
    }
    virtual CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override {
        return static_cast<CefLifeSpanHandler*>(this);
    }
    virtual CefRefPtr<CefFocusHandler> GetFocusHandler() override {
        return static_cast<CefFocusHandler*>(this);
    }
    virtual CefRefPtr<CefLoadHandler> GetLoadHandler() override { return static_cast<CefLoadHandler*>(this); }
    virtual CefRefPtr<CefRenderHandler> GetRenderHandler() override { return static_cast<CefRenderHandler*>(this); }
    virtual CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return static_cast<CefDownloadHandler*>(this); }
    virtual CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return static_cast<CefPermissionHandler*>(this); }
    virtual CefRefPtr<CefContextMenuHandler> GetContextMenuHandler() override { return static_cast<CefContextMenuHandler*>(this); }

    // CefContextMenuHandler: touch selection quick menu (windowless).
    bool RunContextMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, CefRefPtr<CefContextMenuParams> params, CefRefPtr<CefMenuModel> model, CefRefPtr<CefRunContextMenuCallback> callback) override;
    bool RunQuickMenu(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, const CefPoint& location, const CefSize& size, QuickMenuEditStateFlags edit_state_flags, CefRefPtr<CefRunQuickMenuCallback> callback) override;
    void OnQuickMenuDismissed(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame) override;
    // CefRenderHandler: touch selection handles, drawn by the Dart side.
    void GetTouchHandleSize(CefRefPtr<CefBrowser> browser, cef_horizontal_alignment_t orientation, CefSize& size) override;
    void OnTouchHandleStateChanged(CefRefPtr<CefBrowser> browser, const CefTouchHandleState& state) override;

	bool OnProcessMessageReceived(
        CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		CefProcessId source_process,
		CefRefPtr<CefProcessMessage> message) override;

    
    // CefDisplayHandler methods:
    virtual void OnTitleChange(CefRefPtr<CefBrowser> browser,
                               const CefString& title) override;
    virtual void OnAddressChange(CefRefPtr<CefBrowser> browser,
                                 CefRefPtr<CefFrame> frame,
                                 const CefString& url) override;
    virtual bool OnCursorChange(CefRefPtr<CefBrowser> browser,
                                CefCursorHandle cursor,
                                cef_cursor_type_t type,
                                const CefCursorInfo& custom_cursor_info) override;
    virtual bool OnTooltip(CefRefPtr<CefBrowser> browser, CefString& text) override;
    virtual bool OnConsoleMessage(CefRefPtr<CefBrowser> browser,
                                  cef_log_severity_t level,
                                  const CefString& message,
                                  const CefString& source,
                                  int line) override;
    
    // CefLifeSpanHandler methods:
    virtual void OnAfterCreated(CefRefPtr<CefBrowser> browser) override;
    virtual bool DoClose(CefRefPtr<CefBrowser> browser) override;
    virtual void OnBeforeClose(CefRefPtr<CefBrowser> browser) override;
    virtual bool OnBeforePopup(CefRefPtr<CefBrowser> browser,
                               CefRefPtr<CefFrame> frame,
                               int popup_id,
                               const CefString& target_url,
                               const CefString& target_frame_name,
                               WindowOpenDisposition target_disposition,
                               bool user_gesture,
                               const CefPopupFeatures& popupFeatures,
                               CefWindowInfo& windowInfo,
                               CefRefPtr<CefClient>& client,
                               CefBrowserSettings& settings,
                               CefRefPtr<CefDictionaryValue>& extra_info,
                               bool* no_javascript_access) override;
    
    virtual void OnTakeFocus(CefRefPtr<CefBrowser> browser, bool next) override;
    virtual bool OnSetFocus(CefRefPtr<CefBrowser> browser, FocusSource source) override;
    virtual void OnGotFocus(CefRefPtr<CefBrowser> browser) override;

    // CefLoadHandler methods:
    virtual void OnLoadError(CefRefPtr<CefBrowser> browser,
                             CefRefPtr<CefFrame> frame,
                             ErrorCode errorCode,
                             const CefString& errorText,
                             const CefString& failedUrl) override;
    virtual void OnLoadEnd(CefRefPtr<CefBrowser> browser,
                           CefRefPtr<CefFrame> frame,
                           int httpStatusCode) override;
    virtual void OnLoadStart(CefRefPtr<CefBrowser> browser,
                             CefRefPtr<CefFrame> frame,
                             CefLoadHandler::TransitionType transition_type) override;
    
    // CefRenderHandler methods:
    virtual void GetViewRect(CefRefPtr<CefBrowser> browser, CefRect& rect) override;
    virtual void OnPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList& dirtyRects, const void* buffer, int width, int height) override;
    virtual void OnAcceleratedPaint(CefRefPtr<CefBrowser> browser, PaintElementType type, const RectList& dirtyRects, const CefAcceleratedPaintInfo& info) override;
    virtual bool GetScreenInfo(CefRefPtr<CefBrowser> browser, CefScreenInfo& screen_info) override;
    virtual void OnPopupShow(CefRefPtr<CefBrowser> browser, bool show) override;
    virtual void OnPopupSize(CefRefPtr<CefBrowser> browser, const CefRect& rect) override;
    virtual bool StartDragging(CefRefPtr<CefBrowser> browser,
                               CefRefPtr<CefDragData> drag_data,
                               DragOperationsMask allowed_ops,
                               int x,
                               int y) override;
    virtual void OnImeCompositionRangeChanged(CefRefPtr<CefBrowser> browser,const CefRange& selection_range,const CefRenderHandler::RectList& character_bounds) override;

    // CefDownloadHandler methods:
    virtual bool OnBeforeDownload(CefRefPtr<CefBrowser> browser,
                                CefRefPtr<CefDownloadItem> download_item,
                                const CefString& suggested_name,
                                CefRefPtr<CefBeforeDownloadCallback> callback) override;
    virtual void OnDownloadUpdated(CefRefPtr<CefBrowser> browser,
                                 CefRefPtr<CefDownloadItem> download_item,
                                 CefRefPtr<CefDownloadItemCallback> callback) override;

    // CefPermissionHandler methods:
    virtual bool OnRequestMediaAccessPermission(CefRefPtr<CefBrowser> browser,
                                                CefRefPtr<CefFrame> frame,
                                                const CefString& requesting_origin,
                                                uint32_t requested_permissions,
                                                CefRefPtr<CefMediaAccessCallback> callback) override;
    virtual bool OnShowPermissionPrompt(CefRefPtr<CefBrowser> browser,
                                        uint64_t prompt_id,
                                        const CefString& requesting_origin,
                                        uint32_t requested_permissions,
                                        CefRefPtr<CefPermissionPromptCallback> callback) override;
    virtual void OnDismissPermissionPrompt(CefRefPtr<CefBrowser> browser,
                                           uint64_t prompt_id,
                                           cef_permission_request_result_t result) override;

    // Permission action methods (safe to call from any thread):
    // |allowedPermissions| must be 0 (deny) or the full requested mask.
    void respondMediaAccess(uint64_t requestId, uint32_t allowedPermissions);
    // |result| is a cef_permission_request_result_t.
    void respondPermissionPrompt(uint64_t requestId, int result);

    // Overrides the decision Chromium stored for |origin| in the persistent
    // profile. |kind| is "notifications", "geolocation", "clipboard" or "midi";
    // |value| is a cef_content_setting_values_t (0 = default/ask again,
    // 1 = allow, 2 = block). Returns false for an unknown |kind|. Safe to call
    // from any thread.
    bool setPermissionSetting(const std::string& origin, const std::string& kind, int value);
    // Reads the decision stored for |origin| in the persistent profile and
    // passes it to |callback| on the UI thread: a cef_content_setting_values_t
    // (0 = none stored, 1 = allow, 2 = block), or -1 for an unknown |kind|.
    void getPermissionSetting(const std::string& origin, const std::string& kind, std::function<void(int)> callback);

    // Download action methods:
    void continueDownload(uint32_t downloadId, const std::string& downloadPath, bool showDialog);
    void cancelDownload(uint32_t downloadId);
    void pauseDownload(uint32_t downloadId);
    void resumeDownload(uint32_t downloadId);

    // Request that all existing browser windows close.
    void CloseAllBrowsers(bool force_close);

    void closeBrowser(int browserId);
    void createBrowser(std::string url, bool isPrivate, std::function<void(int)> callback);

    // Notify the browser that it has been hidden or shown.
    void wasHidden(int browserId, bool hidden);

    // Drives one external BeginFrame for every live browser (GPU path only).
    // Marshals to the CEF UI thread; safe to call from any thread.
    void sendExternalBeginFrame();

    // Diagnostic (GPU path): warn once if no accelerated-paint frame has arrived
    // shortly after a browser is created — the symptom of an unavailable GPU
    // shared texture, which would otherwise be a silent black webview.
    void warnIfNoAcceleratedFrame();

    void sendScrollEvent(int browserId, int x, int y, int deltaX, int deltaY);
    void sendTouchEvent(int browserId, const CefTouchEvent &ev);
    void changeSize(int browserId, float a_dpi, double width, double height);
    void cursorClick(int browserId, int x, int y, bool up);
    void cursorMove(int browserId, int x, int y, bool dragging);
    void sendKeyEvent(CefKeyEvent& ev);
    void loadUrl(int browserId, std::string url);
    void goForward(int browserId);
    void goBack(int browserId);
    void reload(int browserId);
    // "Desktop site" for one tab: sends a desktop Chrome user agent instead of
    // the default mobile one, then loads the page again. Off returns the tab
    // to the default.
    void setDesktopMode(int browserId, bool desktop);
    // Runs a quick menu action for the touch selection: see QuickMenuAction.
    void quickMenuAction(int browserId, int action);
    void openDevTools(int browserId);
    bool canGoForward(int browserId);
    bool canGoBack(int browserId);

    void imeSetComposition(int browserId, std::string text);
    void imeCommitText(int browserId, std::string text);
    void setClientFocus(int browserId, bool focus);

    // Native IME pipeline (Windows WM_IME_*): operate on the currently focused
    // browser. |text| is UTF-16 read from the IMM composition string.
    CefRefPtr<CefBrowser> getFocusedBrowser();
    void imeSetCompositionNative(const std::wstring& text, int cursor);
    void imeCommitTextNative(const std::wstring& text);
    void imeFinishComposition();

    void setCookie(const std::string& domain, const std::string& key, const std::string& value);
    void deleteCookie(const std::string& domain, const std::string& key);
    void visitAllCookies(std::function<void(std::map<std::string, std::map<std::string, std::string>>)> callback);
    void visitUrlCookies(const std::string& domain, const bool& isHttpOnly, std::function<void(std::map<std::string, std::map<std::string, std::string>>)> callback);

    void setJavaScriptChannels(int browserId, const std::vector<std::string> channels);
    void sendJavaScriptChannelCallBack(const bool error, const std::string result, const std::string callbackId, const int browserId, const std::string frameId);
    void executeJavaScript(int browserId, const std::string code, std::function<void(CefRefPtr<CefValue>)> callback = nullptr);

private:
    // List of existing browser windows. Only accessed on the CEF UI thread.
    std::unordered_map<int, browser_info> browser_map_;

    std::unordered_map<std::string, std::function<void(CefRefPtr<CefValue>)>> js_callbacks_;

    // Download callbacks maps keyed by downloadId
    std::unordered_map<uint32_t, CefRefPtr<CefBeforeDownloadCallback>> download_before_callbacks_;
    std::unordered_map<uint32_t, CefRefPtr<CefDownloadItemCallback>> download_item_callbacks_;

    // Pending permission requests. Only accessed on the CEF UI thread.
    struct PendingMediaAccess {
        int browserId;
        uint32_t requested;
        CefRefPtr<CefMediaAccessCallback> callback;
    };
    struct PendingPermissionPrompt {
        int browserId;
        CefRefPtr<CefPermissionPromptCallback> callback;
    };
    std::unordered_map<uint64_t, PendingMediaAccess> media_access_callbacks_;
    std::unordered_map<uint64_t, PendingPermissionPrompt> permission_prompt_callbacks_;
    uint64_t next_media_request_id_ = 1;

#ifdef WEBVIEW_CEF_GPU_TEXTURE
    // GPU diagnostic state: whether any accelerated-paint frame has arrived, and
    // whether the "no GPU frame" warning was already logged (log it once).
    // Only declared on GPU builds so non-GPU builds don't see unused fields.
    bool received_accelerated_frame_ = false;
    bool gpu_warning_logged_ = false;
#endif

    // Include the default reference counting implementation.
    IMPLEMENT_REFCOUNTING(WebviewHandler);

};

#endif  // CEF_TESTS_CEFSIMPLE_SIMPLE_HANDLER_H_
