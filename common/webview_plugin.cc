#include "webview_plugin.h"

#ifdef OS_MAC
#include <include/wrapper/cef_library_loader.h>
#endif

#include <math.h>
#include <memory>
#include <thread>
#include <iostream>
#include <unordered_map>
#include "webview_handler.h"
#include <filesystem>

namespace webview_cef {
	CefMainArgs mainArgs;
	CefRefPtr<WebviewApp> app;
	CefString userAgent;
	bool isCefInitialized = false;

#ifdef OS_MAC
	std::string g_macSubprocessPath;
	std::string g_macFrameworkDirPath;
	std::string g_macMainBundlePath;

	void setMacCEFPaths(const std::string& subprocessPath,
	                    const std::string& frameworkDirPath,
	                    const std::string& mainBundlePath) {
		g_macSubprocessPath = subprocessPath;
		g_macFrameworkDirPath = frameworkDirPath;
		g_macMainBundlePath = mainBundlePath;
	}
#endif

    WebviewPlugin::WebviewPlugin() {
		m_handler = new WebviewHandler();
	}

    WebviewPlugin::~WebviewPlugin() {
		uninitCallback();
		m_handler->CloseAllBrowsers(true);
		m_handler = nullptr;
		if(!m_renderers.empty()){
			m_renderers.clear();
		}
	}

	void WebviewPlugin::initCallback() {
		if (!m_init)
		{
			m_handler->onPaintCallback = [=, this](int browserId, const void* buffer, int32_t width, int32_t height) {
				if (m_renderers.find(browserId) != m_renderers.end() && m_renderers[browserId] != nullptr) {
					m_renderers[browserId]->onFrame(buffer, width, height);
				}
			};

			m_handler->onAcceleratedPaintCallback = [=, this](int browserId, const void* sharedHandle, int32_t width, int32_t height, int32_t format) {
				if (m_renderers.find(browserId) != m_renderers.end() && m_renderers[browserId] != nullptr) {
					m_renderers[browserId]->onAcceleratedFrame(sharedHandle, width, height, format);
				}
			};
#if defined(OS_LINUX)
			m_handler->onAcceleratedPaintInfoCallback = [=, this](int browserId, const CefAcceleratedPaintInfo &info, const CefRenderHandler::RectList &dirtyRects, int32_t width, int32_t height)
			{
				auto it = m_renderers.find(browserId);
				if (it != m_renderers.end() && it->second)
				{
					it->second->onAcceleratedFrame(info, dirtyRects, width, height);
				}
			};
			m_handler->onAcceleratedPopupPaintCallback = [=, this](int browserId, const CefAcceleratedPaintInfo &info, const CefRenderHandler::RectList &dirtyRects, int32_t width, int32_t height)
			{
				auto it = m_renderers.find(browserId);
				if (it != m_renderers.end() && it->second)
				{
					it->second->onAcceleratedPopupFrame(info, dirtyRects, width, height);
				}
			};
#endif
			m_handler->onPopupChanged = [=, this](int browserId, bool visible, const CefRect &rect)
			{
				auto it = m_renderers.find(browserId);
				if (it != m_renderers.end() && it->second)
				{
					it->second->onPopupChanged(visible, rect);
				}
			};

			m_handler->onTooltipEvent = [=, this](int browserId, std::string text) {
				if (m_invokeFunc) {
					WValue* bId = webview_value_new_int(browserId);
					WValue* wText = webview_value_new_string(const_cast<char*>(text.c_str()));
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "text", wText);
					m_invokeFunc("onTooltip", retMap);
					webview_value_unref(bId);
					webview_value_unref(wText);
					webview_value_unref(retMap);
				}
			};

			m_handler->onCursorChangedEvent = [=, this](int browserId, int type) {
				if(m_invokeFunc){
					WValue* bId = webview_value_new_int(browserId);
					WValue* wType = webview_value_new_int(type);
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "type", wType);
					m_invokeFunc("onCursorChanged", retMap);
					webview_value_unref(bId);
					webview_value_unref(wType);
					webview_value_unref(retMap);
				}
			};

			m_handler->onConsoleMessageEvent = [=, this](int browserId, int level, std::string message, std::string source, int line){
				if(m_invokeFunc){
					WValue* bId = webview_value_new_int(browserId);
					WValue* wLevel = webview_value_new_int(level);
					WValue* wMessage = webview_value_new_string(const_cast<char*>(message.c_str()));
					WValue* wSource = webview_value_new_string(const_cast<char*>(source.c_str()));
					WValue* wLine = webview_value_new_int(line);
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "level", wLevel);
					webview_value_set_string(retMap, "message", wMessage);
					webview_value_set_string(retMap, "source", wSource);
					webview_value_set_string(retMap, "line", wLine);
					m_invokeFunc("onConsoleMessage", retMap);
					webview_value_unref(bId);
					webview_value_unref(wLevel);
					webview_value_unref(wMessage);
					webview_value_unref(wSource);
					webview_value_unref(wLine);
					webview_value_unref(retMap);
				}
			};

			m_handler->onUrlChangedEvent = [=, this](int browserId, std::string url)
			{
				if (m_invokeFunc)
				{
					WValue* bId = webview_value_new_int(browserId);
					WValue* wUrl = webview_value_new_string(const_cast<char*>(url.c_str()));
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "url", wUrl);
					m_invokeFunc("urlChanged", retMap);
					webview_value_unref(bId);
					webview_value_unref(wUrl);
					webview_value_unref(retMap);
				}
			};

			m_handler->onTitleChangedEvent = [=, this](int browserId, std::string title)
			{
				if (m_invokeFunc)
				{
					WValue* bId = webview_value_new_int(browserId);
					WValue* wTitle = webview_value_new_string(const_cast<char*>(title.c_str()));
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "title", wTitle);
					m_invokeFunc("titleChanged", retMap);
					webview_value_unref(bId);
					webview_value_unref(wTitle);
					webview_value_unref(retMap);
				}
			};

			m_handler->onJavaScriptChannelMessage = [=, this](std::string channelName, std::string message, std::string callbackId, int browserId, std::string frameId)
			{
				if (m_invokeFunc)
				{
					WValue* retMap = webview_value_new_map();
					WValue* channel = webview_value_new_string(const_cast<char*>(channelName.c_str()));
					WValue* msg = webview_value_new_string(const_cast<char*>(message.c_str()));
					WValue* cbId = webview_value_new_string(const_cast<char*>(callbackId.c_str()));
					WValue* bId = webview_value_new_int(browserId);
					WValue* fId = webview_value_new_string(const_cast<char*>(frameId.c_str()));
					webview_value_set_string(retMap, "channel", channel);
					webview_value_set_string(retMap, "message", msg);
					webview_value_set_string(retMap, "callbackId", cbId);
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "frameId", fId);
					m_invokeFunc("javascriptChannelMessage", retMap);
					webview_value_unref(retMap);
					webview_value_unref(channel);
					webview_value_unref(msg);
					webview_value_unref(cbId);
					webview_value_unref(bId);
					webview_value_unref(fId);
				}
			};

			m_handler->onFocusedNodeChangeMessage = [=, this](int nBrowserId, bool bEditable, std::string inputHint)
			{
				// Track editable focus per browser so the platform layer can route
				// raw character keys to the OS IME while a web input is focused
				// (the IME/delta path handles text). Focus moving to a new node
				// also ends any prior composition for that browser.
				auto rit = m_renderers.find(nBrowserId);
				if (rit != m_renderers.end() && rit->second) {
					rit->second->editableFocused = bEditable;
					rit->second->composing = false;
				}
				if (m_invokeFunc)
				{
					WValue* bId = webview_value_new_int(int64_t(nBrowserId));
					WValue* editable = webview_value_new_bool(bEditable);
					WValue* hint = webview_value_new_string(const_cast<char*>(inputHint.c_str()));
					WValue* retMap = webview_value_new_map();
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "editable", editable);
					webview_value_set_string(retMap, "inputHint", hint);
					m_invokeFunc("onFocusedNodeChangeMessage", retMap);
					webview_value_unref(bId);
					webview_value_unref(editable);
					webview_value_unref(hint);
					webview_value_unref(retMap);
				}
			};

			m_handler->onImeCompositionRangeChangedMessage = [=, this](int nBrowserId, int32_t x, int32_t y, int32_t height)
			{
				if (m_invokeFunc)
				{
					WValue* bId = webview_value_new_int(nBrowserId);
					WValue* retMap = webview_value_new_map();
					WValue* xValue = webview_value_new_int(x);
					WValue* yValue = webview_value_new_int(y);
					WValue* hValue = webview_value_new_int(height);
					webview_value_set_string(retMap, "browserId", bId);
					webview_value_set_string(retMap, "x", xValue);
					webview_value_set_string(retMap, "y", yValue);
					webview_value_set_string(retMap, "height", hValue);
					m_invokeFunc("onImeCompositionRangeChangedMessage", retMap);
					webview_value_unref(bId);
					webview_value_unref(xValue);
					webview_value_unref(yValue);
					webview_value_unref(hValue);
					webview_value_unref(retMap);
				}
			};


			// Touch selection. Fields are sent as plain ints/doubles in a map.
			auto sendSelectionEvent = [=, this](const char* method, std::initializer_list<std::pair<const char*, WValue*>> fields)
			{
				WValue* retMap = webview_value_new_map();
				for (const auto& field : fields) {
					webview_value_set_string(retMap, field.first, field.second);
					webview_value_unref(field.second);
				}
				m_invokeFunc(method, retMap);
				webview_value_unref(retMap);
			};

			m_handler->onQuickMenuEvent = [=, this](int nBrowserId, bool visible, int32_t x, int32_t y, int32_t width, int32_t height, int flags)
			{
				if (!m_invokeFunc)
					return;
				sendSelectionEvent("onQuickMenu", {
					{"browserId", webview_value_new_int(nBrowserId)},
					{"visible", webview_value_new_bool(visible)},
					{"x", webview_value_new_int(x)},
					{"y", webview_value_new_int(y)},
					{"width", webview_value_new_int(width)},
					{"height", webview_value_new_int(height)},
					{"flags", webview_value_new_int(flags)},
				});
			};

			m_handler->onTouchHandleEvent = [=, this](int nBrowserId, int handleId, int flags, bool enabled, int orientation, int32_t x, int32_t y, float alpha)
			{
				if (!m_invokeFunc)
					return;
				sendSelectionEvent("onTouchHandle", {
					{"browserId", webview_value_new_int(nBrowserId)},
					{"id", webview_value_new_int(handleId)},
					{"flags", webview_value_new_int(flags)},
					{"enabled", webview_value_new_bool(enabled)},
					{"orientation", webview_value_new_int(orientation)},
					{"x", webview_value_new_int(x)},
					{"y", webview_value_new_int(y)},
					{"alpha", webview_value_new_double(alpha)},
				});
			};

            m_handler->onLoadStart = [=, this](int nBrowserId, std::string urlId)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* uId = webview_value_new_string(const_cast<char*>(urlId.c_str()));
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "urlId", uId);
                    m_invokeFunc("onLoadStart", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(uId);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onLoadEnd = [=, this](int nBrowserId, std::string urlId)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* uId = webview_value_new_string(const_cast<char*>(urlId.c_str()));
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "urlId", uId);
                    m_invokeFunc("onLoadEnd", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(uId);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onLoadErrorEvent = [=, this](int nBrowserId, int errorCode, std::string errorText, std::string failedUrl, bool isMainFrame)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* errCode = webview_value_new_int(errorCode);
                    WValue* errText = webview_value_new_string(const_cast<char*>(errorText.c_str()));
                    WValue* fUrl = webview_value_new_string(const_cast<char*>(failedUrl.c_str()));
                    WValue* mainFrame = webview_value_new_bool(isMainFrame);
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "errorCode", errCode);
                    webview_value_set_string(retMap, "errorText", errText);
                    webview_value_set_string(retMap, "failedUrl", fUrl);
                    webview_value_set_string(retMap, "isMainFrame", mainFrame);
                    m_invokeFunc("onLoadError", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(errCode);
                    webview_value_unref(errText);
                    webview_value_unref(fUrl);
                    webview_value_unref(mainFrame);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onBeforeDownloadEvent = [=, this](int nBrowserId, uint32_t downloadId, std::string url, std::string suggestedName, std::string contentDisposition, std::string mimeType, int64_t totalBytes)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* dId = webview_value_new_int(int64_t(downloadId));
                    WValue* wUrl = webview_value_new_string(const_cast<char*>(url.c_str()));
                    WValue* wName = webview_value_new_string(const_cast<char*>(suggestedName.c_str()));
                    WValue* wDisp = webview_value_new_string(const_cast<char*>(contentDisposition.c_str()));
                    WValue* wMime = webview_value_new_string(const_cast<char*>(mimeType.c_str()));
                    WValue* wTotal = webview_value_new_int(totalBytes);
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "downloadId", dId);
                    webview_value_set_string(retMap, "url", wUrl);
                    webview_value_set_string(retMap, "suggestedName", wName);
                    webview_value_set_string(retMap, "contentDisposition", wDisp);
                    webview_value_set_string(retMap, "mimeType", wMime);
                    webview_value_set_string(retMap, "totalBytes", wTotal);
                    m_invokeFunc("onBeforeDownload", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(dId);
                    webview_value_unref(wUrl);
                    webview_value_unref(wName);
                    webview_value_unref(wDisp);
                    webview_value_unref(wMime);
                    webview_value_unref(wTotal);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onPermissionRequestEvent = [=, this](int nBrowserId, uint64_t requestId, bool isMedia, std::string origin, uint32_t permissions)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* rId = webview_value_new_int(int64_t(requestId));
                    WValue* wMedia = webview_value_new_bool(isMedia);
                    WValue* wOrigin = webview_value_new_string(const_cast<char*>(origin.c_str()));
                    WValue* wPerms = webview_value_new_int(int64_t(permissions));
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "requestId", rId);
                    webview_value_set_string(retMap, "isMedia", wMedia);
                    webview_value_set_string(retMap, "origin", wOrigin);
                    webview_value_set_string(retMap, "permissions", wPerms);
                    m_invokeFunc("onPermissionRequest", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(rId);
                    webview_value_unref(wMedia);
                    webview_value_unref(wOrigin);
                    webview_value_unref(wPerms);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onPermissionDismissedEvent = [=, this](int nBrowserId, uint64_t requestId, bool isMedia)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* rId = webview_value_new_int(int64_t(requestId));
                    WValue* wMedia = webview_value_new_bool(isMedia);
                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "requestId", rId);
                    webview_value_set_string(retMap, "isMedia", wMedia);
                    m_invokeFunc("onPermissionDismissed", retMap);
                    webview_value_unref(bId);
                    webview_value_unref(rId);
                    webview_value_unref(wMedia);
                    webview_value_unref(retMap);
                }
            };

            m_handler->onDownloadUpdatedEvent = [=, this](int nBrowserId, uint32_t downloadId, std::string url, std::string fullPath, int64_t receivedBytes, int64_t totalBytes, int64_t currentSpeed, int percentComplete, bool isInProgress, bool isComplete, bool isCanceled, bool isInterrupted, int interruptReason)
            {
                if (m_invokeFunc)
                {
                    WValue* bId = webview_value_new_int(nBrowserId);
                    WValue* dId = webview_value_new_int(int64_t(downloadId));
                    WValue* wUrl = webview_value_new_string(const_cast<char*>(url.c_str()));
                    WValue* wPath = webview_value_new_string(const_cast<char*>(fullPath.c_str()));
                    WValue* wRecv = webview_value_new_int(receivedBytes);
                    WValue* wTotal = webview_value_new_int(totalBytes);
                    WValue* wSpeed = webview_value_new_int(currentSpeed);
                    WValue* wPercent = webview_value_new_int(percentComplete);
                    WValue* wInProgress = webview_value_new_bool(isInProgress);
                    WValue* wComplete = webview_value_new_bool(isComplete);
                    WValue* wCanceled = webview_value_new_bool(isCanceled);
                    WValue* wInterrupted = webview_value_new_bool(isInterrupted);
                    WValue* wReason = webview_value_new_int(interruptReason);

                    WValue* retMap = webview_value_new_map();
                    webview_value_set_string(retMap, "browserId", bId);
                    webview_value_set_string(retMap, "downloadId", dId);
                    webview_value_set_string(retMap, "url", wUrl);
                    webview_value_set_string(retMap, "fullPath", wPath);
                    webview_value_set_string(retMap, "receivedBytes", wRecv);
                    webview_value_set_string(retMap, "totalBytes", wTotal);
                    webview_value_set_string(retMap, "currentSpeed", wSpeed);
                    webview_value_set_string(retMap, "percentComplete", wPercent);
                    webview_value_set_string(retMap, "isInProgress", wInProgress);
                    webview_value_set_string(retMap, "isComplete", wComplete);
                    webview_value_set_string(retMap, "isCanceled", wCanceled);
                    webview_value_set_string(retMap, "isInterrupted", wInterrupted);
                    webview_value_set_string(retMap, "interruptReason", wReason);

                    m_invokeFunc("onDownloadUpdated", retMap);

                    webview_value_unref(bId);
                    webview_value_unref(dId);
                    webview_value_unref(wUrl);
                    webview_value_unref(wPath);
                    webview_value_unref(wRecv);
                    webview_value_unref(wTotal);
                    webview_value_unref(wSpeed);
                    webview_value_unref(wPercent);
                    webview_value_unref(wInProgress);
                    webview_value_unref(wComplete);
                    webview_value_unref(wCanceled);
                    webview_value_unref(wInterrupted);
                    webview_value_unref(wReason);
                    webview_value_unref(retMap);
                }
            };

			m_init = true;
		}
	}

	void WebviewPlugin::uninitCallback(){
		m_handler->onPaintCallback = nullptr;
		m_handler->onAcceleratedPaintCallback = nullptr;
#if defined(OS_LINUX)
		m_handler->onAcceleratedPaintInfoCallback = nullptr;
		m_handler->onAcceleratedPopupPaintCallback = nullptr;
#endif
		m_handler->onPopupChanged = nullptr;
		m_handler->onTooltipEvent = nullptr;
		m_handler->onCursorChangedEvent = nullptr;
		m_handler->onConsoleMessageEvent = nullptr;
		m_handler->onUrlChangedEvent = nullptr;
		m_handler->onTitleChangedEvent = nullptr;
		m_handler->onJavaScriptChannelMessage = nullptr;
		m_handler->onFocusedNodeChangeMessage = nullptr;
		m_handler->onImeCompositionRangeChangedMessage = nullptr;
		m_handler->onLoadStart = nullptr;
		m_handler->onLoadEnd = nullptr;
		m_handler->onLoadErrorEvent = nullptr;
		m_handler->onBeforeDownloadEvent = nullptr;
		m_handler->onDownloadUpdatedEvent = nullptr;
		m_handler->onPermissionRequestEvent = nullptr;
		m_handler->onPermissionDismissedEvent = nullptr;
		m_init = false;
	}


   	void WebviewPlugin::HandleMethodCall(std::string name, WValue* values, std::function<void(int ,WValue*)> result) {
		if (name.compare("init") == 0){
			if(!isCefInitialized){
				if(values != nullptr){
					userAgent = CefString(webview_value_get_string(values));
				}
				startCEF();
			}
			initCallback();
			result(1, nullptr);
		}
		else if (name.compare("quit") == 0) {
			//only call this method when you want to quit the app
			stopCEF();
			result(1, nullptr);
		}
		else if (name.compare("create") == 0) {
			WValue* url_val = webview_value_get_list_value(values, 0);
			WValue* private_val = webview_value_get_list_value(values, 1);

			std::string url = webview_value_get_string(url_val);
			bool isPrivate = webview_value_get_bool(private_val);

			m_handler->createBrowser(url, isPrivate, [=, this](int browserId) {
				std::shared_ptr<WebviewTexture> renderer = m_createTextureFunc();
				m_renderers[browserId] = renderer;
				WValue	*response = webview_value_new_list();
				webview_value_append(response, webview_value_new_int(browserId));
				webview_value_append(response, webview_value_new_int(renderer->textureId));
				result(1, response);
				webview_value_unref(response);
			});
		}
		else if (name.compare("close") == 0) {
			int browserId = int(webview_value_get_int(values));
			m_handler->closeBrowser(browserId);
			if(m_renderers.find(browserId) != m_renderers.end() && m_renderers[browserId] != nullptr) {
				m_renderers[browserId].reset();
			}
			result(1, nullptr);
		}
		else if (name.compare("loadUrl") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto url = webview_value_get_string(webview_value_get_list_value(values, 1));
			if(url != nullptr){
				m_handler->loadUrl(browserId, url);
				result(1, nullptr);
			}
		}
		else if (name.compare("setSize") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto dpi = webview_value_get_double(webview_value_get_list_value(values, 1));
			const auto width = webview_value_get_double(webview_value_get_list_value(values, 2));
			const auto height = webview_value_get_double(webview_value_get_list_value(values, 3));
			m_handler->changeSize(browserId, (float)dpi, width, height);
			result(1, nullptr);
		}
		else if (name.compare("cursorClickDown") == 0 
			|| name.compare("cursorClickUp") == 0 
			|| name.compare("cursorMove") == 0 
			|| name.compare("cursorDragging") == 0) {
			result(cursorAction(values, name), nullptr);
		}
		else if (name.compare("setScrollDelta") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			auto x = webview_value_get_int(webview_value_get_list_value(values, 1));
			auto y = webview_value_get_int(webview_value_get_list_value(values, 2));
			auto deltaX = webview_value_get_int(webview_value_get_list_value(values, 3));
			auto deltaY = webview_value_get_int(webview_value_get_list_value(values, 4));
			m_handler->sendScrollEvent(browserId, (int)x, (int)y, (int)deltaX, (int)deltaY);
			result(1, nullptr);
		}
		else if (name.compare("sendTouchEvent") == 0)
		{
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			int type = int(webview_value_get_int(webview_value_get_list_value(values, 1)));
			int touchId = int(webview_value_get_int(webview_value_get_list_value(values, 2)));
			double x = webview_value_get_double(webview_value_get_list_value(values, 3));
			double y = webview_value_get_double(webview_value_get_list_value(values, 4));
			int modifiers = int(webview_value_get_int(webview_value_get_list_value(values, 5)));

			CefTouchEvent touchEvent;
			touchEvent.id = touchId;
			touchEvent.x = (float)x;
			touchEvent.y = (float)y;
			touchEvent.radius_x = 0.0f;
			touchEvent.radius_y = 0.0f;
			touchEvent.rotation_angle = 0.0f;
			touchEvent.pressure = 1.0f;
			touchEvent.type = static_cast<cef_touch_event_type_t>(type);
			touchEvent.modifiers = modifiers;
			touchEvent.pointer_type = CEF_POINTER_TYPE_TOUCH;

			m_handler->sendTouchEvent(browserId, touchEvent);
			result(1, nullptr);
		}
		else if (name.compare("goForward") == 0) {
			int browserId = int(webview_value_get_int(values));
			m_handler->goForward(browserId);
			result(1, nullptr);
		}
		else if (name.compare("goBack") == 0) {
			int browserId = int(webview_value_get_int(values));
			m_handler->goBack(browserId);
			result(1, nullptr);
		}
		else if (name.compare("reload") == 0) {
			int browserId = int(webview_value_get_int(values));
			m_handler->reload(browserId);
			result(1, nullptr);
		}
		else if (name.compare("setDesktopMode") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			bool desktop = webview_value_get_bool(webview_value_get_list_value(values, 1));
			m_handler->setDesktopMode(browserId, desktop);
			result(1, nullptr);
		}
		else if (name.compare("quickMenuAction") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			int action = int(webview_value_get_int(webview_value_get_list_value(values, 1)));
			m_handler->quickMenuAction(browserId, action);
			result(1, nullptr);
		}
		else if (name.compare("wasHidden") == 0)
		{
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			bool hidden = webview_value_get_bool(webview_value_get_list_value(values, 1));
			m_handler->wasHidden(browserId, hidden);
			result(1, nullptr);
		}
		else if (name.compare("openDevTools") == 0) {			
			int browserId = int(webview_value_get_int(values));
			m_handler->openDevTools(browserId);
			result(1, nullptr);
		}
		else if (name.compare("imeSetComposition") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto text = webview_value_get_string(webview_value_get_list_value(values, 1));
			// Non-empty preedit → composition active; empty preedit means the IME
			// cleared it (e.g. the user deleted the last composing letter).
			setComposingForBrowser(browserId, text != nullptr && text[0] != '\0');
			m_handler->imeSetComposition(browserId, text);
			result(1, nullptr);
		} 
		else if (name.compare("imeCommitText") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto text = webview_value_get_string(webview_value_get_list_value(values, 1));
			// Commit ends the active composition.
			setComposingForBrowser(browserId, false);
			m_handler->imeCommitText(browserId, text);
			result(1, nullptr);
		} 
		else if (name.compare("setClientFocus") == 0) {
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			if (m_renderers.find(browserId) != m_renderers.end() && m_renderers[browserId] != nullptr) {
				bool focused = webview_value_get_bool(webview_value_get_list_value(values, 1));
				m_renderers[browserId].get()->isFocused = focused;
				// Losing focus ends any composition: the OS IME drops marked text,
				// but CEF's SetFocus(false) does not blur the DOM node, so no
				// FocusedNodeChanged fires to clear it — a stale flag would then
				// mis-route the first keys after the webview is refocused.
				if (!focused) {
					m_renderers[browserId].get()->composing = false;
				}
				m_handler->setClientFocus(browserId, focused);
			}
			result(1, nullptr);
		}
		else if(name.compare("setCookie") == 0){
			const auto domain = webview_value_get_string(webview_value_get_list_value(values, 0));
			const auto key = webview_value_get_string(webview_value_get_list_value(values, 1));
			const auto value = webview_value_get_string(webview_value_get_list_value(values, 2));
			m_handler->setCookie(domain, key, value);
			result(1, nullptr);
		}
		else if (name.compare("deleteCookie") == 0) {
			const auto domain = webview_value_get_string(webview_value_get_list_value(values, 0));
			const auto key = webview_value_get_string(webview_value_get_list_value(values, 1));
			m_handler->deleteCookie(domain, key);
			result(1, nullptr);
		}
		else if (name.compare("visitAllCookies") == 0) {
			m_handler->visitAllCookies([=](std::map<std::string, std::map<std::string, std::string>> cookies){
				WValue* retMap = webview_value_new_map();
				for (auto &cookie : cookies)
				{
					WValue* tempMap = webview_value_new_map();
					for (auto &c : cookie.second)
					{
						WValue * val = webview_value_new_string(const_cast<char *>(c.second.c_str()));
						webview_value_set_string(tempMap, c.first.c_str(), val);
						webview_value_unref(val);
					}
					webview_value_set_string(retMap, cookie.first.c_str(), tempMap);
					webview_value_unref(tempMap);
				}
				result(1, retMap);	
				webview_value_unref(retMap);
			});
		}
		else if (name.compare("visitUrlCookies") == 0) {
			const auto domain = webview_value_get_string(webview_value_get_list_value(values, 0));
			const auto isHttpOnly = webview_value_get_bool(webview_value_get_list_value(values, 1));
			m_handler->visitUrlCookies(domain, isHttpOnly,[=](std::map<std::string, std::map<std::string, std::string>> cookies){
				WValue* retMap = webview_value_new_map();
				for (auto &cookie : cookies)
				{
					WValue* tempMap = webview_value_new_map();
					for (auto &c : cookie.second)
					{
						WValue * val = webview_value_new_string(const_cast<char *>(c.second.c_str()));
						webview_value_set_string(tempMap, c.first.c_str(), val);
						webview_value_unref(val);
					}
					webview_value_set_string(retMap, cookie.first.c_str(), tempMap);
					webview_value_unref(tempMap);
				}
				result(1, retMap);	
				webview_value_unref(retMap);
			});
		}
		else if(name.compare("setJavaScriptChannels") == 0){
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			WValue *list = webview_value_get_list_value(values, 1);
			auto len = webview_value_get_len(list);
			std::vector<std::string> channels;
			for(size_t i = 0; i < len; i++){
				auto channel = webview_value_get_string(webview_value_get_list_value(list, i));
				channels.push_back(channel);
			}
			m_handler->setJavaScriptChannels(browserId, channels);
			result(1, nullptr);
		}
		else if (name.compare("sendJavaScriptChannelCallBack") == 0) {
			const auto error = webview_value_get_bool(webview_value_get_list_value(values, 0));
			const auto ret = webview_value_get_string(webview_value_get_list_value(values, 1));
			const auto callbackId = webview_value_get_string(webview_value_get_list_value(values, 2));
			const auto browserId = int(webview_value_get_int(webview_value_get_list_value(values, 3)));
			const auto frameId = webview_value_get_string(webview_value_get_list_value(values, 4));
			m_handler->sendJavaScriptChannelCallBack(error, ret, callbackId, browserId, frameId);
			result(1, nullptr);
		}
		else if (name.compare("sendKeyEvent") == 0) {
			int type = int(webview_value_get_int(webview_value_get_list_value(values, 1)));
			int keyCode = int(webview_value_get_int(webview_value_get_list_value(values, 2)));
			int modifiers = int(webview_value_get_int(webview_value_get_list_value(values, 3)));
			int character = int(webview_value_get_int(webview_value_get_list_value(values, 4)));
			int unmodifiedCharacter = int(webview_value_get_int(webview_value_get_list_value(values, 5)));
			
			CefKeyEvent keyEvent;
			keyEvent.type = static_cast<cef_key_event_type_t>(type);
			keyEvent.windows_key_code = keyCode;
			keyEvent.modifiers = modifiers;
			keyEvent.character = static_cast<char16_t>(character);
			keyEvent.unmodified_character = static_cast<char16_t>(unmodifiedCharacter);
			
			sendKeyEvent(keyEvent);
			result(1, nullptr);
		}
		else if(name.compare("hasNativeKeySupport") == 0) {
#if defined(HAS_GTK) || defined(OS_WIN) || defined(OS_MAC)
			// Desktop Linux (GTK via processKeyEventForCEF), Windows (WM_KEYDOWN)
			// and macOS (NSEventMaskKeyDown) all deliver keys to CEF natively.
			bool hasNativeKeySupport = true;
#else
			// eLinux (no GTK): use Dart-side handling.
			bool hasNativeKeySupport = false;
#endif
			WValue* ret = webview_value_new_bool(hasNativeKeySupport);
			result(1, ret);
			webview_value_unref(ret);
		}
		else if(name.compare("executeJavaScript") == 0){
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto code = webview_value_get_string(webview_value_get_list_value(values, 1));
			m_handler->executeJavaScript(browserId, code);
			result(1, nullptr);
		}
		else if(name.compare("evaluateJavascript") == 0){
			int browserId = int(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto code = webview_value_get_string(webview_value_get_list_value(values, 1));
			m_handler->executeJavaScript(browserId, code, [=](CefRefPtr<CefValue> values){
                WValue* retValue;

                if (values == nullptr) {
                    result(1, nullptr);
                    return;
                }

                switch(values->GetType()) {
                    case VTYPE_BOOL:
                        retValue = webview_value_new_bool(values->GetBool());
                        break;
                    case VTYPE_DOUBLE:
                        retValue = webview_value_new_double(values->GetDouble());
                        break;
                    case VTYPE_INT:
                        retValue = webview_value_new_int(values->GetInt());
                        break;
                    case VTYPE_STRING:
                        retValue = webview_value_new_string(values->GetString().ToString().c_str());
                        break;
                    case VTYPE_LIST: {
                        retValue = webview_value_new_list();
                        CefRefPtr<CefListValue> list = values->GetList();
                        
                        if (list) {
                            for (size_t i = 0; i < list->GetSize(); ++i) {
                                CefValueType type = list->GetType(i);
                                CefRefPtr<CefValue> listItem = list->GetValue(i);

                                if (type == VTYPE_INT) {
                                    webview_value_append(retValue, webview_value_new_int(listItem->GetInt()));
                                } else if (type == VTYPE_BOOL) {
                                    webview_value_append(retValue, webview_value_new_bool(listItem->GetBool()));
                                } else if (type == VTYPE_STRING) {
                                    webview_value_append(retValue, webview_value_new_string(listItem->GetString().ToString().c_str()));
                                } else if (type == VTYPE_DOUBLE) {
                                    webview_value_append(retValue, webview_value_new_double(listItem->GetDouble()));
                                } else {
                                    continue;
                                }
                            }
                        }
                        break;
                    }
                    default:
                        // Return null as fallback
                        result(1, nullptr);
                        return;
                }

				result(1, retValue);
				webview_value_unref(retValue);
			});
		}
		else if (name.compare("continueDownload") == 0) {
			uint32_t downloadId = uint32_t(webview_value_get_int(webview_value_get_list_value(values, 0)));
			const auto downloadPath = webview_value_get_string(webview_value_get_list_value(values, 1));
			bool showDialog = webview_value_get_bool(webview_value_get_list_value(values, 2));
			m_handler->continueDownload(downloadId, downloadPath ? downloadPath : "", showDialog);
			result(1, nullptr);
		}
		else if (name.compare("respondMediaAccess") == 0) {
			uint64_t requestId = uint64_t(webview_value_get_int(webview_value_get_list_value(values, 0)));
			uint32_t allowed = uint32_t(webview_value_get_int(webview_value_get_list_value(values, 1)));
			m_handler->respondMediaAccess(requestId, allowed);
			result(1, nullptr);
		}
		else if (name.compare("setPermissionSetting") == 0) {
			const auto origin = webview_value_get_string(webview_value_get_list_value(values, 0));
			const auto kind = webview_value_get_string(webview_value_get_list_value(values, 1));
			int settingValue = int(webview_value_get_int(webview_value_get_list_value(values, 2)));
			bool ok = m_handler->setPermissionSetting(origin ? origin : "", kind ? kind : "", settingValue);
			WValue *ret = webview_value_new_bool(ok);
			result(1, ret);
			webview_value_unref(ret);
		}
		else if (name.compare("getPermissionSetting") == 0) {
			const auto origin = webview_value_get_string(webview_value_get_list_value(values, 0));
			const auto kind = webview_value_get_string(webview_value_get_list_value(values, 1));
			m_handler->getPermissionSetting(origin ? origin : "", kind ? kind : "", [=](int settingValue) {
				WValue *ret = webview_value_new_int(settingValue);
				result(1, ret);
				webview_value_unref(ret);
			});
		}
		else if (name.compare("respondPermissionPrompt") == 0) {
			uint64_t requestId = uint64_t(webview_value_get_int(webview_value_get_list_value(values, 0)));
			int permissionResult = int(webview_value_get_int(webview_value_get_list_value(values, 1)));
			m_handler->respondPermissionPrompt(requestId, permissionResult);
			result(1, nullptr);
		}
		else if (name.compare("cancelDownload") == 0) {
			uint32_t downloadId = uint32_t(webview_value_get_int(values));
			m_handler->cancelDownload(downloadId);
			result(1, nullptr);
		}
		else if (name.compare("canGoForward") == 0)
		{
			int browserId = int(webview_value_get_int(values));
			bool canGo = m_handler->canGoForward(browserId);
			WValue *ret = webview_value_new_bool(canGo);
			result(1, ret);
			webview_value_unref(ret);
		}
		else if (name.compare("canGoBack") == 0)
		{
			int browserId = int(webview_value_get_int(values));
			bool canGo = m_handler->canGoBack(browserId);
			WValue *ret = webview_value_new_bool(canGo);
			result(1, ret);
			webview_value_unref(ret);
		}

		else if (name.compare("pauseDownload") == 0) {
			uint32_t downloadId = uint32_t(webview_value_get_int(values));
			m_handler->pauseDownload(downloadId);
			result(1, nullptr);
		}
		else if (name.compare("resumeDownload") == 0) {
			uint32_t downloadId = uint32_t(webview_value_get_int(values));
			m_handler->resumeDownload(downloadId);
			result(1, nullptr);
		}
		else {
			result = 0;
		}
	}

	void WebviewPlugin::imeSetCompositionNative(const std::wstring& text, int cursor)
	{
		m_handler->imeSetCompositionNative(text, cursor);
	}

	void WebviewPlugin::imeCommitTextNative(const std::wstring& text)
	{
		m_handler->imeCommitTextNative(text);
	}

	void WebviewPlugin::imeFinishCompositionNative()
	{
		m_handler->imeFinishComposition();
	}

	void WebviewPlugin::sendKeyEvent(CefKeyEvent& ev)
	{
		m_handler->sendKeyEvent(ev);
		if(ev.type == KEYEVENT_RAWKEYDOWN && ev.windows_key_code == 0x7B && (ev.modifiers & EVENTFLAG_CONTROL_DOWN) != 0){
			for(auto render : m_renderers){
				if(render.second.get()->isFocused){
					m_handler->openDevTools(render.first);
				}
			}
		}
	}

	void WebviewPlugin::setInvokeMethodFunc(std::function<void(std::string, WValue*)> func){
		m_invokeFunc = func;
	}

	void WebviewPlugin::setCreateTextureFunc(std::function<std::shared_ptr<WebviewTexture>()> func)
	{
		m_createTextureFunc = func;
	}
	
	bool WebviewPlugin::getAnyBrowserFocused(){
		for(auto render : m_renderers){
			if(render.second != nullptr && render.second.get()->isFocused){
				return true;
			}
		}
		return false;
	}

	int WebviewPlugin::focusedBrowserId(){
		for(auto& render : m_renderers){
			if(render.second != nullptr && render.second->isFocused){
				return render.first;
			}
		}
		return -1;
	}

	bool WebviewPlugin::isEditableFocused(){
		int id = focusedBrowserId();
		if(id < 0){
			return false;
		}
		auto it = m_renderers.find(id);
		return it != m_renderers.end() && it->second && it->second->editableFocused;
	}

	bool WebviewPlugin::isComposing(){
		int id = focusedBrowserId();
		if(id < 0){
			return false;
		}
		auto it = m_renderers.find(id);
		return it != m_renderers.end() && it->second && it->second->composing;
	}

	void WebviewPlugin::setComposingForBrowser(int browserId, bool composing){
		auto it = m_renderers.find(browserId);
		if(it != m_renderers.end() && it->second){
			it->second->composing = composing;
		}
	}

	void WebviewPlugin::tickBeginFrame(){
		if (m_handler) {
			m_handler->sendExternalBeginFrame();
		}
	}
	
	int WebviewPlugin::cursorAction(WValue *args, std::string name) {
		if (!args || webview_value_get_len(args) != 3) {
			return 0;
		}
		int browserId = int(webview_value_get_int(webview_value_get_list_value(args, 0)));
		int x = int(webview_value_get_int(webview_value_get_list_value(args, 1)));
		int y = int(webview_value_get_int(webview_value_get_list_value(args, 2)));
		if (name.compare("cursorClickDown") == 0) {
			m_handler->cursorClick(browserId, x, y, false);
		}
		else if (name.compare("cursorClickUp") == 0) {
			m_handler->cursorClick(browserId, x, y, true);
		}
		else if (name.compare("cursorMove") == 0) {
			m_handler->cursorMove(browserId, x, y, false);
		}
		else if (name.compare("cursorDragging") == 0) {
			m_handler->cursorMove(browserId, x, y, true);
		}
		return 1;
	}

	int initCEFProcesses(CefMainArgs args)
	{
		mainArgs = args;
		return initCEFProcesses();
	}

	int initCEFProcesses()
	{
#ifdef OS_MAC
		CefScopedLibraryLoader loader;
		if(!loader.LoadInMain()) {
			printf("load cef err");
		}
#endif
		// handler = new WebviewHandler();
		app = new WebviewApp();
#ifdef OS_MAC
		// No bundled helper resolved → fall back to single-process so consumers
		// that haven't added the CEF helper apps keep working (mode 3 appends
		// the "single-process" switch in OnBeforeCommandLineProcessing).
		if (g_macSubprocessPath.empty()) {
			app->SetProcessMode(3);
		}
#endif
		return CefExecuteProcess(mainArgs, app, nullptr);
	}

	void startCEF()
	{
		CefSettings cefs;
		cefs.windowless_rendering_enabled = true;
		cefs.no_sandbox = true;
		// Opaque white default for browsers created without their own colour
		// (e.g. DevTools). Our webviews set it per browser in
		// WebviewHandler::createBrowser, which is the one CEF actually reads.
		cefs.background_color = CefColorSetARGB(255, 255, 255, 255);
		std::string cachePath = std::string(std::getenv("HOME") ? std::getenv("HOME") : "/tmp") + "/.cache/mechanix_browser/cef_cache"; 
		std::filesystem::create_directories(cachePath); 
		CefString(&cefs.root_cache_path).FromString(cachePath);
		if(!userAgent.empty()){
			CefString(&cefs.user_agent_product) = userAgent;
		}
		//locale language setting
		//CefString(&cefs.locale) = "zh-CN";
#ifdef OS_MAC
		//cef message loop handle by MainApplication on mac
		cefs.external_message_pump = true;
		// Multi-process: point CEF at the bundled helper executable and the
		// framework. The platform layer fills these from the app bundle.
		if (!g_macSubprocessPath.empty()) {
			CefString(&cefs.browser_subprocess_path) = g_macSubprocessPath;
		}
		if (!g_macFrameworkDirPath.empty()) {
			CefString(&cefs.framework_dir_path) = g_macFrameworkDirPath;
		}
		if (!g_macMainBundlePath.empty()) {
			CefString(&cefs.main_bundle_path) = g_macMainBundlePath;
		}
#else
		//cef message run in another thread on windows/linux
		cefs.multi_threaded_message_loop = true;
#endif
		CefInitialize(mainArgs, cefs, app.get(), nullptr);
	}

	void doMessageLoopWork(){
		CefDoMessageLoopWork();
	}

	void SwapBufferFromBgraToRgba(void* _dest, const void* _src, int width, int height) {
		int32_t* dest = (int32_t*)_dest;
		int32_t* src = (int32_t*)_src;
		int32_t rgba;
		int32_t bgra;
		int length = width * height;
		for (int i = 0; i < length; i++) {
			bgra = src[i];
			// BGRA in hex = 0xAARRGGBB.
			rgba = (bgra & 0x00ff0000) >> 16 // Red >> Blue.
				| (bgra & 0xff00ff00) // Green Alpha.
				| (bgra & 0x000000ff) << 16; // Blue >> Red.
			dest[i] = rgba;
		}
	}

    void stopCEF()
    {
		CefShutdown();
		std::cerr << "[webview_cef] CefShutdown: complete" << std::endl;
	}
}
