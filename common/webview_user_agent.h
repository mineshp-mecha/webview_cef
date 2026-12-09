#ifndef WEBVIEW_USER_AGENT_H_
#define WEBVIEW_USER_AGENT_H_

#include "include/cef_version.h"

#define WEBVIEW_CEF_STRINGIFY_(x) #x
#define WEBVIEW_CEF_STRINGIFY(x) WEBVIEW_CEF_STRINGIFY_(x)
// The Chromium version CEF was built from, e.g. "152.0.7977.83".
#define WEBVIEW_CEF_CHROME_VERSION                  \
    WEBVIEW_CEF_STRINGIFY(CHROME_VERSION_MAJOR) "." \
    WEBVIEW_CEF_STRINGIFY(CHROME_VERSION_MINOR) "." \
    WEBVIEW_CEF_STRINGIFY(CHROME_VERSION_BUILD) "." \
    WEBVIEW_CEF_STRINGIFY(CHROME_VERSION_PATCH)

namespace webview_cef {

// Default for every page. "like Android" and "Mobile" get sites to serve their
// mobile layout (amazon.in looks for "Android"). A plain "Android 14" made
// Google send Meet and Maps links to their Android apps, which cannot open
// here. Plasma Mobile (Angelfish) and Ubuntu Touch (Morph) use the same form.
inline constexpr char kMobileUserAgent[] =
    "Mozilla/5.0 (Linux; Mechanix, like Android 14) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/" WEBVIEW_CEF_CHROME_VERSION
    " Mobile Safari/537.36";

// "Desktop site": what desktop Chrome on Linux sends. Chrome reports x86_64
// on every Linux machine, so this does too.
inline constexpr char kDesktopUserAgent[] =
    "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/" WEBVIEW_CEF_CHROME_VERSION
    " Safari/537.36";

}  // namespace webview_cef

#endif  // WEBVIEW_USER_AGENT_H_
