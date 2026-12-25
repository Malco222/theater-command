#pragma once
// A stand-in for the Mac's JavaScriptCore, for Tools/rules_ahead/run.sh: the names Rules/RulesHost.cpp uses for the
// rules INSIDE the game, and no engine behind them (shim.cpp: a context is never made). So in the proof "the rules
// inside the game" is "no engine at all", which is all the proof needs of it: nothing can be told ahead there.
#include <cstddef>
typedef struct OpaqueJSContext* JSGlobalContextRef;
typedef const struct OpaqueJSContext* JSContextRef;
typedef struct OpaqueJSString* JSStringRef;
typedef const struct OpaqueJSValue* JSValueRef;
typedef struct OpaqueJSValue* JSObjectRef;
typedef struct OpaqueJSClass* JSClassRef;
typedef char16_t JSChar;
typedef unsigned JSPropertyAttributes;
enum { kJSPropertyAttributeNone = 0 };
typedef JSValueRef (*JSObjectCallAsFunctionCallback)(JSContextRef, JSObjectRef, JSObjectRef, size_t, const JSValueRef[], JSValueRef*);
JSGlobalContextRef JSGlobalContextCreate(JSClassRef);
void JSGlobalContextRelease(JSGlobalContextRef);
JSObjectRef JSContextGetGlobalObject(JSContextRef);
JSStringRef JSStringCreateWithUTF8CString(const char*);
JSStringRef JSStringCreateWithCharacters(const JSChar*, size_t);
size_t JSStringGetLength(JSStringRef);
const JSChar* JSStringGetCharactersPtr(JSStringRef);
void JSStringRelease(JSStringRef);
void JSObjectSetProperty(JSContextRef, JSObjectRef, JSStringRef, JSValueRef, JSPropertyAttributes, JSValueRef*);
JSValueRef JSObjectGetProperty(JSContextRef, JSObjectRef, JSStringRef, JSValueRef*);
JSObjectRef JSObjectMakeFunctionWithCallback(JSContextRef, JSStringRef, JSObjectCallAsFunctionCallback);
JSValueRef JSObjectCallAsFunction(JSContextRef, JSObjectRef, JSObjectRef, size_t, const JSValueRef[], JSValueRef*);
JSValueRef JSEvaluateScript(JSContextRef, JSStringRef, JSObjectRef, JSStringRef, int, JSValueRef*);
bool JSValueIsObject(JSContextRef, JSValueRef);
bool JSValueIsUndefined(JSContextRef, JSValueRef);
JSObjectRef JSValueToObject(JSContextRef, JSValueRef, JSValueRef*);
double JSValueToNumber(JSContextRef, JSValueRef, JSValueRef*);
JSStringRef JSValueToStringCopy(JSContextRef, JSValueRef, JSValueRef*);
JSValueRef JSValueMakeString(JSContextRef, JSStringRef);
JSValueRef JSValueMakeUndefined(JSContextRef);
void JSValueProtect(JSContextRef, JSValueRef);
void JSValueUnprotect(JSContextRef, JSValueRef);
