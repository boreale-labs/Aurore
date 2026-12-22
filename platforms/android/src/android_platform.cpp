// SPDX-FileCopyrightText: 2023 xfangfang
// SPDX-License-Identifier: Apache-2.0

#include <arpa/inet.h>
#include <jni.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <aurore/core/strings_compat.hpp>

#include <cstring>

#include <aurore/core/application.hpp>
#include <aurore/core/i18n.hpp>
#include <aurore/core/logger.hpp>
#include <aurore/core/system_appearance.hpp>
#include <aurore/platforms/android/android_platform.hpp>
#include <aurore/platforms/sdl/sdl.hpp>

namespace aurore
{

// SDL's JNI environment and Java activity, named otherwise by SDL3
static void* sdlJNIEnv()
{
#ifdef __SDL3__
    return SDL_GetAndroidJNIEnv();
#else
    return SDL_AndroidGetJNIEnv();
#endif
}

static void* sdlActivity()
{
#ifdef __SDL3__
    return SDL_GetAndroidActivity();
#else
    return SDL_AndroidGetActivity();
#endif
}

// A Java exception left pending makes the next JNI call abort: logged and
// cleared. True when there was one.
static bool clearException(JNIEnv* env)
{
    if (!env->ExceptionCheck())
        return false;
    env->ExceptionDescribe();
    env->ExceptionClear();
    return true;
}

// PlatformUtils and its static method `name`; false, nothing to delete,
// when either is not there
static bool findUtilsMethod(JNIEnv* env, const char* name, const char* signature, jclass* utilsClass,
    jmethodID* method)
{
    *utilsClass = env->FindClass("org/libsdl/app/PlatformUtils");
    if (clearException(env) || *utilsClass == nullptr)
        return false;
    *method = env->GetStaticMethodID(*utilsClass, name, signature);
    if (clearException(env) || *method == nullptr)
    {
        env->DeleteLocalRef(*utilsClass);
        return false;
    }
    return true;
}

// `text`, UTF-8, as a Java string: NewStringUTF reads "modified UTF-8",
// which a character outside the BMP (an emoji) is not. Null when it cannot.
static jstring javaString(JNIEnv* env, const std::string& text)
{
    jstring result   = nullptr;
    jbyteArray bytes = env->NewByteArray((jsize)text.size());
    if (clearException(env) || bytes == nullptr)
        return nullptr;
    env->SetByteArrayRegion(bytes, 0, (jsize)text.size(), reinterpret_cast<const jbyte*>(text.data()));
    jclass stringClass = env->FindClass("java/lang/String");
    if (!clearException(env) && stringClass != nullptr)
    {
        jmethodID init  = env->GetMethodID(stringClass, "<init>", "([BLjava/lang/String;)V");
        jstring charset = nullptr;
        if (!clearException(env) && init != nullptr)
            charset = env->NewStringUTF("UTF-8");
        if (!clearException(env) && charset != nullptr)
        {
            result = (jstring)env->NewObject(stringClass, init, bytes, charset);
            if (clearException(env))
                result = nullptr;
        }
        if (charset != nullptr)
            env->DeleteLocalRef(charset);
        env->DeleteLocalRef(stringClass);
    }
    env->DeleteLocalRef(bytes);
    return result;
}

bool static getPlatformBool(const std::string& method, bool defaultValue = false)
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID jmethod;
    if (!findUtilsMethod(env, method.c_str(), "()Z", &utilsClass, &jmethod))
        return defaultValue;
    jboolean value = env->CallStaticBooleanMethod(utilsClass, jmethod);
    if (clearException(env))
        value = defaultValue;
    env->DeleteLocalRef(utilsClass);
    return value;
}

int static getPlatformInt(const std::string& method, int defaultValue = 100)
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID jmethod;
    if (!findUtilsMethod(env, method.c_str(), "()I", &utilsClass, &jmethod))
        return defaultValue;
    jint value = env->CallStaticIntMethod(utilsClass, jmethod);
    if (clearException(env))
        value = defaultValue;
    env->DeleteLocalRef(utilsClass);
    return value;
}

bool AndroidPlatform::canShowBatteryLevel()
{
    return getPlatformBool("isBatterySupported");
}

int AndroidPlatform::getBatteryLevel()
{
    return getPlatformInt("getBatteryLevel");
}

bool AndroidPlatform::isBatteryCharging()
{
    return getPlatformBool("isBatteryCharging");
}

bool AndroidPlatform::canShowWirelessLevel()
{
    return getPlatformBool("isWifiSupported");
}

bool AndroidPlatform::hasWirelessConnection()
{
    return getPlatformBool("isWifiConnected");
}

int AndroidPlatform::getWirelessLevel()
{
    int level = getPlatformInt("getWifiSignalStrength");
    if (level >= -60)
    {
        return 3;
    }
    else if (level >= -70)
    {
        return 2;
    }
    else if (level >= -80)
    {
        return 1;
    }
    return 0;
}

bool AndroidPlatform::hasEthernetConnection()
{
    return getPlatformBool("isEthernetConnected");
}

std::string AndroidPlatform::getIpAddress()
{
    std::string ipaddr = "-";
    int sock;
    struct ifconf conf;
    char data[4096];
    struct ifreq* ifr;
    struct sockaddr_in* sock_addr;

    sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0)
    {
        return "-";
    }

    conf.ifc_len = sizeof(data);
    conf.ifc_buf = (caddr_t)data;
    if (ioctl(sock, SIOCGIFCONF, &conf) < 0)
    {
        close(sock);
        return "-";
    }

    ifr = (struct ifreq*)data;
    while ((char*)ifr < data + conf.ifc_len)
    {
        if (ifr->ifr_addr.sa_family == AF_INET && memcmp(ifr->ifr_name, "lo", 2) != 0)
        {
            sock_addr          = (struct sockaddr_in*)&ifr->ifr_addr;
            const char* result = inet_ntoa(sock_addr->sin_addr);
            if (result)
            {
                ipaddr = std::string { result };
                break;
            }
        }
        ifr = (struct ifreq*)((char*)ifr + sizeof(*ifr));
    }
    close(sock);

    return ipaddr;
}

std::string AndroidPlatform::getDnsServer()
{
    return "-";
}

void AndroidPlatform::openBrowser(std::string url)
{
    if (!isBrowserUrl(url))
    {
        Logger::warning("open url: refused, not an http(s) link");
        return;
    }
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID openBrowserMethod;
    if (!findUtilsMethod(env, "openBrowser", "(Ljava/lang/String;)V", &utilsClass, &openBrowserMethod))
        return;
    jstring jurl = javaString(env, url);
    if (jurl != nullptr)
    {
        env->CallStaticVoidMethod(utilsClass, openBrowserMethod, jurl);
        clearException(env);
        env->DeleteLocalRef(jurl);
    }
    env->DeleteLocalRef(utilsClass);
}

float AndroidPlatform::getBacklightBrightness()
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID jmethod;
    if (!findUtilsMethod(env, "getAppScreenBrightness", "(Landroid/app/Activity;)F", &utilsClass, &jmethod))
        return 0.0f;
    auto activity = (jobject)sdlActivity();
    if (activity == nullptr)
    {
        env->DeleteLocalRef(utilsClass);
        return 0.0f;
    }
    jfloat value = env->CallStaticFloatMethod(utilsClass, jmethod, activity);
    if (clearException(env))
        value = 0.0f;
    env->DeleteLocalRef(activity);
    env->DeleteLocalRef(utilsClass);
    return value;
}

void AndroidPlatform::setBacklightBrightness(float brightness)
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID method;
    if (!findUtilsMethod(env, "setAppScreenBrightness", "(Landroid/app/Activity;F)V", &utilsClass, &method))
        return;
    auto activity = (jobject)sdlActivity();
    if (activity == nullptr)
    {
        env->DeleteLocalRef(utilsClass);
        return;
    }
    env->CallStaticVoidMethod(utilsClass, method, activity, brightness);
    clearException(env);
    env->DeleteLocalRef(activity);
    env->DeleteLocalRef(utilsClass);
}

bool AndroidPlatform::canSetBacklightBrightness()
{
    return true;
}

// PlatformUtils.getSafeAreaInsets: the system bars, the display cutout and
// the rounded corners over the SDL surface, in pixels (SDL's window size is
// in pixels on Android), top, right, bottom, left
Insets AndroidPlatform::getSafeAreaInsets()
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    if (env == nullptr)
        return {};
    jclass utilsClass;
    jmethodID method;
    if (!findUtilsMethod(env, "getSafeAreaInsets", "(Landroid/app/Activity;)[I", &utilsClass, &method))
        return {};
    auto activity = (jobject)sdlActivity();
    if (activity == nullptr)
    {
        env->DeleteLocalRef(utilsClass);
        return {};
    }
    Insets insets;
    auto values = (jintArray)env->CallStaticObjectMethod(utilsClass, method, activity);
    if (!clearException(env) && values != nullptr)
    {
        if (env->GetArrayLength(values) == 4)
        {
            jint edges[4] = {};
            env->GetIntArrayRegion(values, 0, 4, edges);
            if (!clearException(env))
                insets = { (float)edges[0], (float)edges[1], (float)edges[2], (float)edges[3] };
        }
        env->DeleteLocalRef(values);
    }
    env->DeleteLocalRef(activity);
    env->DeleteLocalRef(utilsClass);
    return insets;
}

// `name(value)` of PlatformUtils, a static method that says whether it did it
static bool callUtils(const char* name, jint value)
{
    auto env = static_cast<JNIEnv*>(sdlJNIEnv());
    jclass utilsClass;
    jmethodID method;
    if (env == nullptr || !findUtilsMethod(env, name, "(I)Z", &utilsClass, &method))
        return false;
    const bool done  = env->CallStaticBooleanMethod(utilsClass, method, value);
    const bool threw = clearException(env);
    env->DeleteLocalRef(utilsClass);
    return done && !threw;
}

AudioPlayer* AndroidPlatform::getSystemSoundPlayer()
{
    if (!this->systemSoundPlayer)
        this->systemSoundPlayer = std::make_unique<SystemSoundPlayer>(
            "android", [](SystemSound sound)
            { return callUtils("playTouchSound", sound == SystemSound::NAVIGATION ? 1 : 0); },
            []
            { return (int64_t)getCPUTimeUsec(); });
    return this->systemSoundPlayer.get();
}

bool AndroidPlatform::playHaptic(Haptic haptic)
{
    // android.view.HapticFeedbackConstants. A slider's end has none of its own
    // (SCROLL_LIMIT is not public).
    switch (haptic)
    {
        case Haptic::TOGGLE_ON:
            return callUtils("performHaptic", 21);
        case Haptic::TOGGLE_OFF:
            return callUtils("performHaptic", 22);
        case Haptic::SELECTION:
            return callUtils("performHaptic", 26); // SEGMENT_TICK
        case Haptic::LONG_PRESS:
            return callUtils("performHaptic", 0);
        case Haptic::CONFIRM:
            return callUtils("performHaptic", 16);
        case Haptic::REJECT:
            return callUtils("performHaptic", 17);
        case Haptic::LIMIT:
            break;
    }
    return false;
}

std::string AndroidPlatform::getSystemProfile()
{
    return "android";
}

// The dynamic colour of the system (Android 12 and later): the accent tone
// `system_accent1_600`, which the wallpaper gives. Resources.getIdentifier
// finds it by name, so an older system, which has none, answers 0 and the
// default accent stays; the dark preference is SDL's, read by the base class.
SystemAppearance AndroidPlatform::getSystemAppearance()
{
    SystemAppearance appearance = SDLPlatform::getSystemAppearance();
    auto env                    = static_cast<JNIEnv*>(sdlJNIEnv());
    auto activity               = (jobject)sdlActivity();
    if (env == nullptr || activity == nullptr)
    {
        if (activity != nullptr && env != nullptr)
            env->DeleteLocalRef(activity);
        return appearance;
    }
    jobject resources       = nullptr;
    jclass activityClass    = env->GetObjectClass(activity);
    jclass resourcesClass   = env->FindClass("android/content/res/Resources");
    jmethodID getResources  = activityClass ? env->GetMethodID(activityClass, "getResources", "()Landroid/content/res/Resources;") : nullptr;
    jmethodID getIdentifier = resourcesClass ? env->GetMethodID(resourcesClass, "getIdentifier",
                                                   "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)I")
                                             : nullptr;
    jmethodID getColor      = resourcesClass ? env->GetMethodID(resourcesClass, "getColor", "(ILandroid/content/res/Resources$Theme;)I") : nullptr;
    if (!clearException(env) && getResources && getIdentifier && getColor)
        resources = env->CallObjectMethod(activity, getResources);
    if (!clearException(env) && resources != nullptr)
    {
        jstring name = env->NewStringUTF("system_accent1_600");
        jstring type = env->NewStringUTF("color");
        jstring pkg  = env->NewStringUTF("android");
        jint id      = env->CallIntMethod(resources, getIdentifier, name, type, pkg);
        bool ok      = !clearException(env);
        env->DeleteLocalRef(name);
        env->DeleteLocalRef(type);
        env->DeleteLocalRef(pkg);
        if (ok && id != 0)
        {
            jint argb = env->CallIntMethod(resources, getColor, id, (jobject) nullptr);
            if (!clearException(env))
                appearance.accent = accentFromAndroid((uint32_t)argb);
        }
        else
            Logger::debug("Accent: this Android has no system_accent1_600 (dynamic colour)");
    }
    if (resources != nullptr)
        env->DeleteLocalRef(resources);
    if (resourcesClass != nullptr)
        env->DeleteLocalRef(resourcesClass);

    // Developer options' animation speed, and "Remove animations" (Settings.Global
    // animator_duration_scale: 1 by default, 0 when off)
    jclass globalClass    = env->FindClass("android/provider/Settings$Global");
    jmethodID getFloat    = globalClass ? env->GetStaticMethodID(globalClass, "getFloat",
                                              "(Landroid/content/ContentResolver;Ljava/lang/String;F)F")
                                        : nullptr;
    jmethodID getResolver = activityClass ? env->GetMethodID(activityClass, "getContentResolver", "()Landroid/content/ContentResolver;")
                                          : nullptr;
    if (!clearException(env) && getFloat && getResolver)
    {
        jobject resolver = env->CallObjectMethod(activity, getResolver);
        if (!clearException(env) && resolver != nullptr)
        {
            jstring key  = env->NewStringUTF("animator_duration_scale");
            jfloat scale = env->CallStaticFloatMethod(globalClass, getFloat, resolver, key, 1.0f);
            if (!clearException(env))
                appearance.motionScale = motionScaleFromAndroid(scale);
            env->DeleteLocalRef(key);
        }
        if (resolver != nullptr)
            env->DeleteLocalRef(resolver);
    }
    if (globalClass != nullptr)
        env->DeleteLocalRef(globalClass);

    if (activityClass != nullptr)
        env->DeleteLocalRef(activityClass);
    env->DeleteLocalRef(activity);
    if (appearance.motionScale)
        Logger::verbose("Motion: the system's animation scale is {}", *appearance.motionScale);
    if (appearance.accent)
        Logger::verbose("Accent: the system's is {}", colorText(*appearance.accent));
    return appearance;
}

} // namespace aurore
