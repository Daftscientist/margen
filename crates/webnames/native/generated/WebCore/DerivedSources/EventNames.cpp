/*
 * Copyright (C) 2005-2024 Apple Inc. All rights reserved.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Library General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public License
 * along with this library; see the file COPYING.LIB.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#include "config.h"
#include "EventNames.h"

#include <wtf/SortedArrayMap.h>

namespace WebCore {

static constexpr StringImpl::StaticStringImpl DOMActivateData("DOMActivate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMCharacterDataModifiedData("DOMCharacterDataModified", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMContentLoadedData("DOMContentLoaded", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMNodeInsertedData("DOMNodeInserted", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMNodeInsertedIntoDocumentData("DOMNodeInsertedIntoDocument", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMNodeRemovedData("DOMNodeRemoved", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMNodeRemovedFromDocumentData("DOMNodeRemovedFromDocument", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl DOMSubtreeModifiedData("DOMSubtreeModified", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl abortData("abort", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl activateData("activate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl activeData("active", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl addsourcebufferData("addsourcebuffer", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl addstreamData("addstream", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl addtrackData("addtrack", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl afterprintData("afterprint", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl animationcancelData("animationcancel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl animationendData("animationend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl animationiterationData("animationiteration", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl animationstartData("animationstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl audioendData("audioend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl audioprocessData("audioprocess", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl audiostartData("audiostart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl autocompleteData("autocomplete", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl autocompleteerrorData("autocompleteerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl auxclickData("auxclick", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl backgroundfetchabortData("backgroundfetchabort", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl backgroundfetchclickData("backgroundfetchclick", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl backgroundfetchfailData("backgroundfetchfail", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl backgroundfetchsuccessData("backgroundfetchsuccess", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforecopyData("beforecopy", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforecutData("beforecut", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforeinputData("beforeinput", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforeloadData("beforeload", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforematchData("beforematch", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforepasteData("beforepaste", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforeprintData("beforeprint", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforetoggleData("beforetoggle", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beforeunloadData("beforeunload", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beginData("begin", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl beginEventData("beginEvent", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl blockedData("blocked", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl blurData("blur", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl boundaryData("boundary", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl bufferedamountlowData("bufferedamountlow", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl bufferedchangeData("bufferedchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl cachedData("cached", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl cancelData("cancel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl canplayData("canplay", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl canplaythroughData("canplaythrough", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl changeData("change", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl chargingchangeData("chargingchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl chargingtimechangeData("chargingtimechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl checkingData("checking", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl clickData("click", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl closeData("close", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl closingData("closing", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl commandData("command", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl completeData("complete", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl compositionendData("compositionend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl compositionstartData("compositionstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl compositionupdateData("compositionupdate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl configurationchangeData("configurationchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl connectData("connect", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl connectingData("connecting", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl connectionstatechangeData("connectionstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl contentvisibilityautostatechangeData("contentvisibilityautostatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl contextmenuData("contextmenu", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl controllerchangeData("controllerchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl cookiechangeData("cookiechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl coordinatorstatechangeData("coordinatorstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl copyData("copy", StringImpl::StringAtom);
#if ENABLE(APPLE_PAY_COUPON_CODE)
static constexpr StringImpl::StaticStringImpl couponcodechangedData("couponcodechanged", StringImpl::StringAtom);
#endif
static constexpr StringImpl::StaticStringImpl cuechangeData("cuechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl currententrychangeData("currententrychange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl cutData("cut", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dataavailableData("dataavailable", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl datachannelData("datachannel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dblclickData("dblclick", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dequeueData("dequeue", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl devicechangeData("devicechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl devicemotionData("devicemotion", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl deviceorientationData("deviceorientation", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dischargingtimechangeData("dischargingtimechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl disconnectData("disconnect", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl disposeData("dispose", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl downloadingData("downloading", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragData("drag", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragendData("dragend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragenterData("dragenter", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragleaveData("dragleave", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragoverData("dragover", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dragstartData("dragstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl dropData("drop", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl durationchangeData("durationchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl emptiedData("emptied", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl encryptedData("encrypted", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl endData("end", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl endEventData("endEvent", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl endedData("ended", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl endstreamingData("endstreaming", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl enterData("enter", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl enterpictureinpictureData("enterpictureinpicture", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl errorData("error", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl exitData("exit", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl fetchData("fetch", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl finishData("finish", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl focusData("focus", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl focusinData("focusin", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl focusoutData("focusout", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl formdataData("formdata", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl fullscreenchangeData("fullscreenchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl fullscreenerrorData("fullscreenerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gamepadconnectedData("gamepadconnected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gamepaddisconnectedData("gamepaddisconnected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gatheringstatechangeData("gatheringstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturechangeData("gesturechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gestureendData("gestureend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturescrollendData("gesturescrollend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturescrollstartData("gesturescrollstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturescrollupdateData("gesturescrollupdate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturestartData("gesturestart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturetapData("gesturetap", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gesturetapdownData("gesturetapdown", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl gotpointercaptureData("gotpointercapture", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl hashchangeData("hashchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl icecandidateData("icecandidate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl icecandidateerrorData("icecandidateerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl iceconnectionstatechangeData("iceconnectionstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl icegatheringstatechangeData("icegatheringstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl immersivechangeData("immersivechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl immersiveerrorData("immersiveerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl inactiveData("inactive", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl inputData("input", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl inputsourceschangeData("inputsourceschange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl installData("install", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl invalidData("invalid", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl keydownData("keydown", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl keypressData("keypress", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl keystatuseschangeData("keystatuseschange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl keyupData("keyup", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl languagechangeData("languagechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl leavepictureinpictureData("leavepictureinpicture", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl levelchangeData("levelchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadData("load", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadeddataData("loadeddata", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadedmetadataData("loadedmetadata", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadendData("loadend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadingData("loading", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadingdoneData("loadingdone", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadingerrorData("loadingerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl loadstartData("loadstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl lostpointercaptureData("lostpointercapture", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl markData("mark", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl merchantvalidationData("merchantvalidation", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl messageData("message", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl messageerrorData("messageerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mousedownData("mousedown", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mouseenterData("mouseenter", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mouseleaveData("mouseleave", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mousemoveData("mousemove", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mouseoutData("mouseout", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mouseoverData("mouseover", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mouseupData("mouseup", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl mousewheelData("mousewheel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl muteData("mute", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl navigateData("navigate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl navigateerrorData("navigateerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl navigatesuccessData("navigatesuccess", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl negotiationneededData("negotiationneeded", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl nexttrackData("nexttrack", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl nomatchData("nomatch", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl notificationclickData("notificationclick", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl notificationcloseData("notificationclose", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl noupdateData("noupdate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl obsoleteData("obsolete", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl offlineData("offline", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl onlineData("online", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl openData("open", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl orientationchangeData("orientationchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pagehideData("pagehide", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pagerevealData("pagereveal", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pageshowData("pageshow", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pageswapData("pageswap", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pasteData("paste", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pauseData("pause", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl payerdetailchangeData("payerdetailchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl paymentauthorizedData("paymentauthorized", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl paymentmethodchangeData("paymentmethodchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl paymentmethodselectedData("paymentmethodselected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl playData("play", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl playingData("playing", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointercancelData("pointercancel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerdownData("pointerdown", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerenterData("pointerenter", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerleaveData("pointerleave", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerlockchangeData("pointerlockchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerlockerrorData("pointerlockerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointermoveData("pointermove", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointeroutData("pointerout", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointeroverData("pointerover", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pointerupData("pointerup", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl popstateData("popstate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl previoustrackData("previoustrack", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl processorerrorData("processorerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl progressData("progress", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pushData("push", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl pushsubscriptionchangeData("pushsubscriptionchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl qualitychangeData("qualitychange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl ratechangeData("ratechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl readystatechangeData("readystatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl redrawData("redraw", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl rejectionhandledData("rejectionhandled", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl releaseData("release", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl removeData("remove", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl removesourcebufferData("removesourcebuffer", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl removestreamData("removestream", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl removetrackData("removetrack", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl repeatData("repeat", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl repeatEventData("repeatEvent", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl resetData("reset", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl resizeData("resize", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl resourcetimingbufferfullData("resourcetimingbufferfull", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl resultData("result", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl resumeData("resume", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl rtctransformData("rtctransform", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl scrollData("scroll", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl scrollendData("scrollend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl securitypolicyviolationData("securitypolicyviolation", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl seekedData("seeked", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl seekingData("seeking", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl selectData("select", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl selectedcandidatepairchangeData("selectedcandidatepairchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl selectendData("selectend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl selectionchangeData("selectionchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl selectstartData("selectstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl shippingaddresschangeData("shippingaddresschange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl shippingcontactselectedData("shippingcontactselected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl shippingmethodselectedData("shippingmethodselected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl shippingoptionchangeData("shippingoptionchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl showData("show", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl signalingstatechangeData("signalingstatechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl slotchangeData("slotchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl soundendData("soundend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl soundstartData("soundstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl sourcecloseData("sourceclose", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl sourceendedData("sourceended", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl sourceopenData("sourceopen", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl speechendData("speechend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl speechstartData("speechstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl squeezeData("squeeze", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl squeezeendData("squeezeend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl squeezestartData("squeezestart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl stalledData("stalled", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl startData("start", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl startedData("started", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl startstreamingData("startstreaming", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl statechangeData("statechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl stopData("stop", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl storageData("storage", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl submitData("submit", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl successData("success", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl suspendData("suspend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl textInputData("textInput", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl timeoutData("timeout", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl timeupdateData("timeupdate", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl toggleData("toggle", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl tonechangeData("tonechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl touchcancelData("touchcancel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl touchendData("touchend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl touchforcechangeData("touchforcechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl touchmoveData("touchmove", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl touchstartData("touchstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl trackData("track", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl transitioncancelData("transitioncancel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl transitionendData("transitionend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl transitionrunData("transitionrun", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl transitionstartData("transitionstart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl uncapturederrorData("uncapturederror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl unhandledrejectionData("unhandledrejection", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl unloadData("unload", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl unmuteData("unmute", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl updateData("update", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl updateendData("updateend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl updatefoundData("updatefound", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl updatereadyData("updateready", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl updatestartData("updatestart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl upgradeneededData("upgradeneeded", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl validatemerchantData("validatemerchant", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl versionchangeData("versionchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl visibilitychangeData("visibilitychange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl voiceschangedData("voiceschanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl volumechangeData("volumechange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl waitingData("waiting", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl waitingforkeyData("waitingforkey", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webglcontextcreationerrorData("webglcontextcreationerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webglcontextlostData("webglcontextlost", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webglcontextrestoredData("webglcontextrestored", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitAnimationEndData("webkitAnimationEnd", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitAnimationIterationData("webkitAnimationIteration", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitAnimationStartData("webkitAnimationStart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitBeforeTextInsertedData("webkitBeforeTextInserted", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitTransitionEndData("webkitTransitionEnd", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitassociateformcontrolsData("webkitassociateformcontrols", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitautofillrequestData("webkitautofillrequest", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitbeforeblurData("webkitbeforeblur", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitbeforefocusData("webkitbeforefocus", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitbeginfullscreenData("webkitbeginfullscreen", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitcurrentplaybacktargetiswirelesschangedData("webkitcurrentplaybacktargetiswirelesschanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitendfullscreenData("webkitendfullscreen", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitfocusedelementdisconnectedData("webkitfocusedelementdisconnected", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitfullscreenchangeData("webkitfullscreenchange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitfullscreenerrorData("webkitfullscreenerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitkeyaddedData("webkitkeyadded", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitkeyerrorData("webkitkeyerror", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitkeymessageData("webkitkeymessage", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitmediasessionmetadatachangedData("webkitmediasessionmetadatachanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitmouseforcechangedData("webkitmouseforcechanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitmouseforcedownData("webkitmouseforcedown", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitmouseforceupData("webkitmouseforceup", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitmouseforcewillbeginData("webkitmouseforcewillbegin", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitneedkeyData("webkitneedkey", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitnetworkinfochangeData("webkitnetworkinfochange", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitplaybacktargetavailabilitychangedData("webkitplaybacktargetavailabilitychanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitpresentationmodechangedData("webkitpresentationmodechanged", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitremovesourcebufferData("webkitremovesourcebuffer", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitsourcecloseData("webkitsourceclose", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitsourceendedData("webkitsourceended", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitsourceopenData("webkitsourceopen", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitsubmitData("webkitsubmit", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl webkitusertextinputData("webkitusertextinput", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl wheelData("wheel", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl writeData("write", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl writeendData("writeend", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl writestartData("writestart", StringImpl::StringAtom);
static constexpr StringImpl::StaticStringImpl zoomData("zoom", StringImpl::StringAtom);

EventNames::EventNames()
    : DOMActivateEvent(DOMActivateData)
    , DOMCharacterDataModifiedEvent(DOMCharacterDataModifiedData)
    , DOMContentLoadedEvent(DOMContentLoadedData)
    , DOMNodeInsertedEvent(DOMNodeInsertedData)
    , DOMNodeInsertedIntoDocumentEvent(DOMNodeInsertedIntoDocumentData)
    , DOMNodeRemovedEvent(DOMNodeRemovedData)
    , DOMNodeRemovedFromDocumentEvent(DOMNodeRemovedFromDocumentData)
    , DOMSubtreeModifiedEvent(DOMSubtreeModifiedData)
    , abortEvent(abortData)
    , activateEvent(activateData)
    , activeEvent(activeData)
    , addsourcebufferEvent(addsourcebufferData)
    , addstreamEvent(addstreamData)
    , addtrackEvent(addtrackData)
    , afterprintEvent(afterprintData)
    , animationcancelEvent(animationcancelData)
    , animationendEvent(animationendData)
    , animationiterationEvent(animationiterationData)
    , animationstartEvent(animationstartData)
    , audioendEvent(audioendData)
    , audioprocessEvent(audioprocessData)
    , audiostartEvent(audiostartData)
    , autocompleteEvent(autocompleteData)
    , autocompleteerrorEvent(autocompleteerrorData)
    , auxclickEvent(auxclickData)
    , backgroundfetchabortEvent(backgroundfetchabortData)
    , backgroundfetchclickEvent(backgroundfetchclickData)
    , backgroundfetchfailEvent(backgroundfetchfailData)
    , backgroundfetchsuccessEvent(backgroundfetchsuccessData)
    , beforecopyEvent(beforecopyData)
    , beforecutEvent(beforecutData)
    , beforeinputEvent(beforeinputData)
    , beforeloadEvent(beforeloadData)
    , beforematchEvent(beforematchData)
    , beforepasteEvent(beforepasteData)
    , beforeprintEvent(beforeprintData)
    , beforetoggleEvent(beforetoggleData)
    , beforeunloadEvent(beforeunloadData)
    , beginEvent(beginData)
    , beginEventEvent(beginEventData)
    , blockedEvent(blockedData)
    , blurEvent(blurData)
    , boundaryEvent(boundaryData)
    , bufferedamountlowEvent(bufferedamountlowData)
    , bufferedchangeEvent(bufferedchangeData)
    , cachedEvent(cachedData)
    , cancelEvent(cancelData)
    , canplayEvent(canplayData)
    , canplaythroughEvent(canplaythroughData)
    , changeEvent(changeData)
    , chargingchangeEvent(chargingchangeData)
    , chargingtimechangeEvent(chargingtimechangeData)
    , checkingEvent(checkingData)
    , clickEvent(clickData)
    , closeEvent(closeData)
    , closingEvent(closingData)
    , commandEvent(commandData)
    , completeEvent(completeData)
    , compositionendEvent(compositionendData)
    , compositionstartEvent(compositionstartData)
    , compositionupdateEvent(compositionupdateData)
    , configurationchangeEvent(configurationchangeData)
    , connectEvent(connectData)
    , connectingEvent(connectingData)
    , connectionstatechangeEvent(connectionstatechangeData)
    , contentvisibilityautostatechangeEvent(contentvisibilityautostatechangeData)
    , contextmenuEvent(contextmenuData)
    , controllerchangeEvent(controllerchangeData)
    , cookiechangeEvent(cookiechangeData)
    , coordinatorstatechangeEvent(coordinatorstatechangeData)
    , copyEvent(copyData)
#if ENABLE(APPLE_PAY_COUPON_CODE)
    , couponcodechangedEvent(couponcodechangedData)
#endif
    , cuechangeEvent(cuechangeData)
    , currententrychangeEvent(currententrychangeData)
    , cutEvent(cutData)
    , dataavailableEvent(dataavailableData)
    , datachannelEvent(datachannelData)
    , dblclickEvent(dblclickData)
    , dequeueEvent(dequeueData)
    , devicechangeEvent(devicechangeData)
    , devicemotionEvent(devicemotionData)
    , deviceorientationEvent(deviceorientationData)
    , dischargingtimechangeEvent(dischargingtimechangeData)
    , disconnectEvent(disconnectData)
    , disposeEvent(disposeData)
    , downloadingEvent(downloadingData)
    , dragEvent(dragData)
    , dragendEvent(dragendData)
    , dragenterEvent(dragenterData)
    , dragleaveEvent(dragleaveData)
    , dragoverEvent(dragoverData)
    , dragstartEvent(dragstartData)
    , dropEvent(dropData)
    , durationchangeEvent(durationchangeData)
    , emptiedEvent(emptiedData)
    , encryptedEvent(encryptedData)
    , endEvent(endData)
    , endEventEvent(endEventData)
    , endedEvent(endedData)
    , endstreamingEvent(endstreamingData)
    , enterEvent(enterData)
    , enterpictureinpictureEvent(enterpictureinpictureData)
    , errorEvent(errorData)
    , exitEvent(exitData)
    , fetchEvent(fetchData)
    , finishEvent(finishData)
    , focusEvent(focusData)
    , focusinEvent(focusinData)
    , focusoutEvent(focusoutData)
    , formdataEvent(formdataData)
    , fullscreenchangeEvent(fullscreenchangeData)
    , fullscreenerrorEvent(fullscreenerrorData)
    , gamepadconnectedEvent(gamepadconnectedData)
    , gamepaddisconnectedEvent(gamepaddisconnectedData)
    , gatheringstatechangeEvent(gatheringstatechangeData)
    , gesturechangeEvent(gesturechangeData)
    , gestureendEvent(gestureendData)
    , gesturescrollendEvent(gesturescrollendData)
    , gesturescrollstartEvent(gesturescrollstartData)
    , gesturescrollupdateEvent(gesturescrollupdateData)
    , gesturestartEvent(gesturestartData)
    , gesturetapEvent(gesturetapData)
    , gesturetapdownEvent(gesturetapdownData)
    , gotpointercaptureEvent(gotpointercaptureData)
    , hashchangeEvent(hashchangeData)
    , icecandidateEvent(icecandidateData)
    , icecandidateerrorEvent(icecandidateerrorData)
    , iceconnectionstatechangeEvent(iceconnectionstatechangeData)
    , icegatheringstatechangeEvent(icegatheringstatechangeData)
    , immersivechangeEvent(immersivechangeData)
    , immersiveerrorEvent(immersiveerrorData)
    , inactiveEvent(inactiveData)
    , inputEvent(inputData)
    , inputsourceschangeEvent(inputsourceschangeData)
    , installEvent(installData)
    , invalidEvent(invalidData)
    , keydownEvent(keydownData)
    , keypressEvent(keypressData)
    , keystatuseschangeEvent(keystatuseschangeData)
    , keyupEvent(keyupData)
    , languagechangeEvent(languagechangeData)
    , leavepictureinpictureEvent(leavepictureinpictureData)
    , levelchangeEvent(levelchangeData)
    , loadEvent(loadData)
    , loadeddataEvent(loadeddataData)
    , loadedmetadataEvent(loadedmetadataData)
    , loadendEvent(loadendData)
    , loadingEvent(loadingData)
    , loadingdoneEvent(loadingdoneData)
    , loadingerrorEvent(loadingerrorData)
    , loadstartEvent(loadstartData)
    , lostpointercaptureEvent(lostpointercaptureData)
    , markEvent(markData)
    , merchantvalidationEvent(merchantvalidationData)
    , messageEvent(messageData)
    , messageerrorEvent(messageerrorData)
    , mousedownEvent(mousedownData)
    , mouseenterEvent(mouseenterData)
    , mouseleaveEvent(mouseleaveData)
    , mousemoveEvent(mousemoveData)
    , mouseoutEvent(mouseoutData)
    , mouseoverEvent(mouseoverData)
    , mouseupEvent(mouseupData)
    , mousewheelEvent(mousewheelData)
    , muteEvent(muteData)
    , navigateEvent(navigateData)
    , navigateerrorEvent(navigateerrorData)
    , navigatesuccessEvent(navigatesuccessData)
    , negotiationneededEvent(negotiationneededData)
    , nexttrackEvent(nexttrackData)
    , nomatchEvent(nomatchData)
    , notificationclickEvent(notificationclickData)
    , notificationcloseEvent(notificationcloseData)
    , noupdateEvent(noupdateData)
    , obsoleteEvent(obsoleteData)
    , offlineEvent(offlineData)
    , onlineEvent(onlineData)
    , openEvent(openData)
    , orientationchangeEvent(orientationchangeData)
    , pagehideEvent(pagehideData)
    , pagerevealEvent(pagerevealData)
    , pageshowEvent(pageshowData)
    , pageswapEvent(pageswapData)
    , pasteEvent(pasteData)
    , pauseEvent(pauseData)
    , payerdetailchangeEvent(payerdetailchangeData)
    , paymentauthorizedEvent(paymentauthorizedData)
    , paymentmethodchangeEvent(paymentmethodchangeData)
    , paymentmethodselectedEvent(paymentmethodselectedData)
    , playEvent(playData)
    , playingEvent(playingData)
    , pointercancelEvent(pointercancelData)
    , pointerdownEvent(pointerdownData)
    , pointerenterEvent(pointerenterData)
    , pointerleaveEvent(pointerleaveData)
    , pointerlockchangeEvent(pointerlockchangeData)
    , pointerlockerrorEvent(pointerlockerrorData)
    , pointermoveEvent(pointermoveData)
    , pointeroutEvent(pointeroutData)
    , pointeroverEvent(pointeroverData)
    , pointerupEvent(pointerupData)
    , popstateEvent(popstateData)
    , previoustrackEvent(previoustrackData)
    , processorerrorEvent(processorerrorData)
    , progressEvent(progressData)
    , pushEvent(pushData)
    , pushsubscriptionchangeEvent(pushsubscriptionchangeData)
    , qualitychangeEvent(qualitychangeData)
    , ratechangeEvent(ratechangeData)
    , readystatechangeEvent(readystatechangeData)
    , redrawEvent(redrawData)
    , rejectionhandledEvent(rejectionhandledData)
    , releaseEvent(releaseData)
    , removeEvent(removeData)
    , removesourcebufferEvent(removesourcebufferData)
    , removestreamEvent(removestreamData)
    , removetrackEvent(removetrackData)
    , repeatEvent(repeatData)
    , repeatEventEvent(repeatEventData)
    , resetEvent(resetData)
    , resizeEvent(resizeData)
    , resourcetimingbufferfullEvent(resourcetimingbufferfullData)
    , resultEvent(resultData)
    , resumeEvent(resumeData)
    , rtctransformEvent(rtctransformData)
    , scrollEvent(scrollData)
    , scrollendEvent(scrollendData)
    , securitypolicyviolationEvent(securitypolicyviolationData)
    , seekedEvent(seekedData)
    , seekingEvent(seekingData)
    , selectEvent(selectData)
    , selectedcandidatepairchangeEvent(selectedcandidatepairchangeData)
    , selectendEvent(selectendData)
    , selectionchangeEvent(selectionchangeData)
    , selectstartEvent(selectstartData)
    , shippingaddresschangeEvent(shippingaddresschangeData)
    , shippingcontactselectedEvent(shippingcontactselectedData)
    , shippingmethodselectedEvent(shippingmethodselectedData)
    , shippingoptionchangeEvent(shippingoptionchangeData)
    , showEvent(showData)
    , signalingstatechangeEvent(signalingstatechangeData)
    , slotchangeEvent(slotchangeData)
    , soundendEvent(soundendData)
    , soundstartEvent(soundstartData)
    , sourcecloseEvent(sourcecloseData)
    , sourceendedEvent(sourceendedData)
    , sourceopenEvent(sourceopenData)
    , speechendEvent(speechendData)
    , speechstartEvent(speechstartData)
    , squeezeEvent(squeezeData)
    , squeezeendEvent(squeezeendData)
    , squeezestartEvent(squeezestartData)
    , stalledEvent(stalledData)
    , startEvent(startData)
    , startedEvent(startedData)
    , startstreamingEvent(startstreamingData)
    , statechangeEvent(statechangeData)
    , stopEvent(stopData)
    , storageEvent(storageData)
    , submitEvent(submitData)
    , successEvent(successData)
    , suspendEvent(suspendData)
    , textInputEvent(textInputData)
    , timeoutEvent(timeoutData)
    , timeupdateEvent(timeupdateData)
    , toggleEvent(toggleData)
    , tonechangeEvent(tonechangeData)
    , touchcancelEvent(touchcancelData)
    , touchendEvent(touchendData)
    , touchforcechangeEvent(touchforcechangeData)
    , touchmoveEvent(touchmoveData)
    , touchstartEvent(touchstartData)
    , trackEvent(trackData)
    , transitioncancelEvent(transitioncancelData)
    , transitionendEvent(transitionendData)
    , transitionrunEvent(transitionrunData)
    , transitionstartEvent(transitionstartData)
    , uncapturederrorEvent(uncapturederrorData)
    , unhandledrejectionEvent(unhandledrejectionData)
    , unloadEvent(unloadData)
    , unmuteEvent(unmuteData)
    , updateEvent(updateData)
    , updateendEvent(updateendData)
    , updatefoundEvent(updatefoundData)
    , updatereadyEvent(updatereadyData)
    , updatestartEvent(updatestartData)
    , upgradeneededEvent(upgradeneededData)
    , validatemerchantEvent(validatemerchantData)
    , versionchangeEvent(versionchangeData)
    , visibilitychangeEvent(visibilitychangeData)
    , voiceschangedEvent(voiceschangedData)
    , volumechangeEvent(volumechangeData)
    , waitingEvent(waitingData)
    , waitingforkeyEvent(waitingforkeyData)
    , webglcontextcreationerrorEvent(webglcontextcreationerrorData)
    , webglcontextlostEvent(webglcontextlostData)
    , webglcontextrestoredEvent(webglcontextrestoredData)
    , webkitAnimationEndEvent(webkitAnimationEndData)
    , webkitAnimationIterationEvent(webkitAnimationIterationData)
    , webkitAnimationStartEvent(webkitAnimationStartData)
    , webkitBeforeTextInsertedEvent(webkitBeforeTextInsertedData)
    , webkitTransitionEndEvent(webkitTransitionEndData)
    , webkitassociateformcontrolsEvent(webkitassociateformcontrolsData)
    , webkitautofillrequestEvent(webkitautofillrequestData)
    , webkitbeforeblurEvent(webkitbeforeblurData)
    , webkitbeforefocusEvent(webkitbeforefocusData)
    , webkitbeginfullscreenEvent(webkitbeginfullscreenData)
    , webkitcurrentplaybacktargetiswirelesschangedEvent(webkitcurrentplaybacktargetiswirelesschangedData)
    , webkitendfullscreenEvent(webkitendfullscreenData)
    , webkitfocusedelementdisconnectedEvent(webkitfocusedelementdisconnectedData)
    , webkitfullscreenchangeEvent(webkitfullscreenchangeData)
    , webkitfullscreenerrorEvent(webkitfullscreenerrorData)
    , webkitkeyaddedEvent(webkitkeyaddedData)
    , webkitkeyerrorEvent(webkitkeyerrorData)
    , webkitkeymessageEvent(webkitkeymessageData)
    , webkitmediasessionmetadatachangedEvent(webkitmediasessionmetadatachangedData)
    , webkitmouseforcechangedEvent(webkitmouseforcechangedData)
    , webkitmouseforcedownEvent(webkitmouseforcedownData)
    , webkitmouseforceupEvent(webkitmouseforceupData)
    , webkitmouseforcewillbeginEvent(webkitmouseforcewillbeginData)
    , webkitneedkeyEvent(webkitneedkeyData)
    , webkitnetworkinfochangeEvent(webkitnetworkinfochangeData)
    , webkitplaybacktargetavailabilitychangedEvent(webkitplaybacktargetavailabilitychangedData)
    , webkitpresentationmodechangedEvent(webkitpresentationmodechangedData)
    , webkitremovesourcebufferEvent(webkitremovesourcebufferData)
    , webkitsourcecloseEvent(webkitsourcecloseData)
    , webkitsourceendedEvent(webkitsourceendedData)
    , webkitsourceopenEvent(webkitsourceopenData)
    , webkitsubmitEvent(webkitsubmitData)
    , webkitusertextinputEvent(webkitusertextinputData)
    , wheelEvent(wheelData)
    , writeEvent(writeData)
    , writeendEvent(writeendData)
    , writestartEvent(writestartData)
    , zoomEvent(zoomData)
    , m_typeInfoMap({
        { "DOMActivate"_s, { EventType::DOMActivate, { EventCategory::MouseClickRelated }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "DOMCharacterDataModified"_s, { EventType::DOMCharacterDataModified, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMContentLoaded"_s, { EventType::DOMContentLoaded, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMNodeInserted"_s, { EventType::DOMNodeInserted, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMNodeInsertedIntoDocument"_s, { EventType::DOMNodeInsertedIntoDocument, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMNodeRemoved"_s, { EventType::DOMNodeRemoved, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMNodeRemovedFromDocument"_s, { EventType::DOMNodeRemovedFromDocument, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "DOMSubtreeModified"_s, { EventType::DOMSubtreeModified, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "abort"_s, { EventType::abort, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "activate"_s, { EventType::activate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "active"_s, { EventType::active, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "addsourcebuffer"_s, { EventType::addsourcebuffer, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "addstream"_s, { EventType::addstream, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "addtrack"_s, { EventType::addtrack, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "afterprint"_s, { EventType::afterprint, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "animationcancel"_s, { EventType::animationcancel, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "animationend"_s, { EventType::animationend, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "animationiteration"_s, { EventType::animationiteration, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "animationstart"_s, { EventType::animationstart, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "audioend"_s, { EventType::audioend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "audioprocess"_s, { EventType::audioprocess, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "audiostart"_s, { EventType::audiostart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "autocomplete"_s, { EventType::autocomplete, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "autocompleteerror"_s, { EventType::autocompleteerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "auxclick"_s, { EventType::auxclick, { EventCategory::MouseClickRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "backgroundfetchabort"_s, { EventType::backgroundfetchabort, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "backgroundfetchclick"_s, { EventType::backgroundfetchclick, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "backgroundfetchfail"_s, { EventType::backgroundfetchfail, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "backgroundfetchsuccess"_s, { EventType::backgroundfetchsuccess, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforecopy"_s, { EventType::beforecopy, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforecut"_s, { EventType::beforecut, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforeinput"_s, { EventType::beforeinput, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforeload"_s, { EventType::beforeload, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforematch"_s, { EventType::beforematch, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforepaste"_s, { EventType::beforepaste, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforeprint"_s, { EventType::beforeprint, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforetoggle"_s, { EventType::beforetoggle, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beforeunload"_s, { EventType::beforeunload, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "begin"_s, { EventType::begin, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "beginEvent"_s, { EventType::beginEvent, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "blocked"_s, { EventType::blocked, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "blur"_s, { EventType::blur, { }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "boundary"_s, { EventType::boundary, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "bufferedamountlow"_s, { EventType::bufferedamountlow, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "bufferedchange"_s, { EventType::bufferedchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "cached"_s, { EventType::cached, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "cancel"_s, { EventType::cancel, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "canplay"_s, { EventType::canplay, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "canplaythrough"_s, { EventType::canplaythrough, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "change"_s, { EventType::change, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "chargingchange"_s, { EventType::chargingchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "chargingtimechange"_s, { EventType::chargingtimechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "checking"_s, { EventType::checking, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "click"_s, { EventType::click, { EventCategory::MouseClickRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "close"_s, { EventType::close, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "closing"_s, { EventType::closing, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "command"_s, { EventType::command, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "complete"_s, { EventType::complete, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "compositionend"_s, { EventType::compositionend, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "compositionstart"_s, { EventType::compositionstart, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "compositionupdate"_s, { EventType::compositionupdate, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "configurationchange"_s, { EventType::configurationchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "connect"_s, { EventType::connect, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "connecting"_s, { EventType::connecting, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "connectionstatechange"_s, { EventType::connectionstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "contentvisibilityautostatechange"_s, { EventType::contentvisibilityautostatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "contextmenu"_s, { EventType::contextmenu, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "controllerchange"_s, { EventType::controllerchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "cookiechange"_s, { EventType::cookiechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "coordinatorstatechange"_s, { EventType::coordinatorstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "copy"_s, { EventType::copy, { }, EventTypeInfo::DefaultEventHandler::No } },
#if ENABLE(APPLE_PAY_COUPON_CODE)
        { "couponcodechanged"_s, { EventType::couponcodechanged, { }, EventTypeInfo::DefaultEventHandler::No } },
#endif
        { "cuechange"_s, { EventType::cuechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "currententrychange"_s, { EventType::currententrychange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "cut"_s, { EventType::cut, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "dataavailable"_s, { EventType::dataavailable, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "datachannel"_s, { EventType::datachannel, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "dblclick"_s, { EventType::dblclick, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "dequeue"_s, { EventType::dequeue, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "devicechange"_s, { EventType::devicechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "devicemotion"_s, { EventType::devicemotion, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "deviceorientation"_s, { EventType::deviceorientation, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "dischargingtimechange"_s, { EventType::dischargingtimechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "disconnect"_s, { EventType::disconnect, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "dispose"_s, { EventType::dispose, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "downloading"_s, { EventType::downloading, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "drag"_s, { EventType::drag, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "dragend"_s, { EventType::dragend, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "dragenter"_s, { EventType::dragenter, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "dragleave"_s, { EventType::dragleave, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "dragover"_s, { EventType::dragover, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "dragstart"_s, { EventType::dragstart, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "drop"_s, { EventType::drop, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "durationchange"_s, { EventType::durationchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "emptied"_s, { EventType::emptied, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "encrypted"_s, { EventType::encrypted, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "end"_s, { EventType::end, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "endEvent"_s, { EventType::endEvent, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "ended"_s, { EventType::ended, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "endstreaming"_s, { EventType::endstreaming, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "enter"_s, { EventType::enter, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "enterpictureinpicture"_s, { EventType::enterpictureinpicture, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "error"_s, { EventType::error, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "exit"_s, { EventType::exit, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "fetch"_s, { EventType::fetch, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "finish"_s, { EventType::finish, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "focus"_s, { EventType::focus, { }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "focusin"_s, { EventType::focusin, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "focusout"_s, { EventType::focusout, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "formdata"_s, { EventType::formdata, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "fullscreenchange"_s, { EventType::fullscreenchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "fullscreenerror"_s, { EventType::fullscreenerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gamepadconnected"_s, { EventType::gamepadconnected, { EventCategory::Gamepad }, EventTypeInfo::DefaultEventHandler::No } },
        { "gamepaddisconnected"_s, { EventType::gamepaddisconnected, { EventCategory::Gamepad }, EventTypeInfo::DefaultEventHandler::No } },
        { "gatheringstatechange"_s, { EventType::gatheringstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturechange"_s, { EventType::gesturechange, { EventCategory::Gesture }, EventTypeInfo::DefaultEventHandler::No } },
        { "gestureend"_s, { EventType::gestureend, { EventCategory::Gesture }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturescrollend"_s, { EventType::gesturescrollend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturescrollstart"_s, { EventType::gesturescrollstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturescrollupdate"_s, { EventType::gesturescrollupdate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturestart"_s, { EventType::gesturestart, { EventCategory::Gesture }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturetap"_s, { EventType::gesturetap, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gesturetapdown"_s, { EventType::gesturetapdown, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "gotpointercapture"_s, { EventType::gotpointercapture, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "hashchange"_s, { EventType::hashchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "icecandidate"_s, { EventType::icecandidate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "icecandidateerror"_s, { EventType::icecandidateerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "iceconnectionstatechange"_s, { EventType::iceconnectionstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "icegatheringstatechange"_s, { EventType::icegatheringstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "immersivechange"_s, { EventType::immersivechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "immersiveerror"_s, { EventType::immersiveerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "inactive"_s, { EventType::inactive, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "input"_s, { EventType::input, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "inputsourceschange"_s, { EventType::inputsourceschange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "install"_s, { EventType::install, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "invalid"_s, { EventType::invalid, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "keydown"_s, { EventType::keydown, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "keypress"_s, { EventType::keypress, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "keystatuseschange"_s, { EventType::keystatuseschange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "keyup"_s, { EventType::keyup, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "languagechange"_s, { EventType::languagechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "leavepictureinpicture"_s, { EventType::leavepictureinpicture, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "levelchange"_s, { EventType::levelchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "load"_s, { EventType::load, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadeddata"_s, { EventType::loadeddata, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadedmetadata"_s, { EventType::loadedmetadata, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadend"_s, { EventType::loadend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loading"_s, { EventType::loading, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadingdone"_s, { EventType::loadingdone, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadingerror"_s, { EventType::loadingerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "loadstart"_s, { EventType::loadstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "lostpointercapture"_s, { EventType::lostpointercapture, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "mark"_s, { EventType::mark, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "merchantvalidation"_s, { EventType::merchantvalidation, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "message"_s, { EventType::message, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "messageerror"_s, { EventType::messageerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "mousedown"_s, { EventType::mousedown, { EventCategory::MouseClickRelated, EventCategory::SimulatedMouse, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "mouseenter"_s, { EventType::mouseenter, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "mouseleave"_s, { EventType::mouseleave, { EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "mousemove"_s, { EventType::mousemove, { EventCategory::MouseMoveRelated, EventCategory::SimulatedMouse, EventCategory::ExtendedTouchRelated }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "mouseout"_s, { EventType::mouseout, { EventCategory::MouseMoveRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "mouseover"_s, { EventType::mouseover, { EventCategory::MouseMoveRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::No } },
        { "mouseup"_s, { EventType::mouseup, { EventCategory::MouseClickRelated, EventCategory::SimulatedMouse, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "mousewheel"_s, { EventType::mousewheel, { EventCategory::Wheel }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "mute"_s, { EventType::mute, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "navigate"_s, { EventType::navigate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "navigateerror"_s, { EventType::navigateerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "navigatesuccess"_s, { EventType::navigatesuccess, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "negotiationneeded"_s, { EventType::negotiationneeded, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "nexttrack"_s, { EventType::nexttrack, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "nomatch"_s, { EventType::nomatch, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "notificationclick"_s, { EventType::notificationclick, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "notificationclose"_s, { EventType::notificationclose, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "noupdate"_s, { EventType::noupdate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "obsolete"_s, { EventType::obsolete, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "offline"_s, { EventType::offline, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "online"_s, { EventType::online, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "open"_s, { EventType::open, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "orientationchange"_s, { EventType::orientationchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pagehide"_s, { EventType::pagehide, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pagereveal"_s, { EventType::pagereveal, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pageshow"_s, { EventType::pageshow, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pageswap"_s, { EventType::pageswap, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "paste"_s, { EventType::paste, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pause"_s, { EventType::pause, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "payerdetailchange"_s, { EventType::payerdetailchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "paymentauthorized"_s, { EventType::paymentauthorized, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "paymentmethodchange"_s, { EventType::paymentmethodchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "paymentmethodselected"_s, { EventType::paymentmethodselected, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "play"_s, { EventType::play, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "playing"_s, { EventType::playing, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pointercancel"_s, { EventType::pointercancel, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerdown"_s, { EventType::pointerdown, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerenter"_s, { EventType::pointerenter, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerleave"_s, { EventType::pointerleave, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerlockchange"_s, { EventType::pointerlockchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pointerlockerror"_s, { EventType::pointerlockerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pointermove"_s, { EventType::pointermove, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerout"_s, { EventType::pointerout, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerover"_s, { EventType::pointerover, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "pointerup"_s, { EventType::pointerup, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "popstate"_s, { EventType::popstate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "previoustrack"_s, { EventType::previoustrack, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "processorerror"_s, { EventType::processorerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "progress"_s, { EventType::progress, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "push"_s, { EventType::push, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "pushsubscriptionchange"_s, { EventType::pushsubscriptionchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "qualitychange"_s, { EventType::qualitychange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "ratechange"_s, { EventType::ratechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "readystatechange"_s, { EventType::readystatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "redraw"_s, { EventType::redraw, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "rejectionhandled"_s, { EventType::rejectionhandled, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "release"_s, { EventType::release, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "remove"_s, { EventType::remove, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "removesourcebuffer"_s, { EventType::removesourcebuffer, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "removestream"_s, { EventType::removestream, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "removetrack"_s, { EventType::removetrack, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "repeat"_s, { EventType::repeat, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "repeatEvent"_s, { EventType::repeatEvent, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "reset"_s, { EventType::reset, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "resize"_s, { EventType::resize, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "resourcetimingbufferfull"_s, { EventType::resourcetimingbufferfull, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "result"_s, { EventType::result, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "resume"_s, { EventType::resume, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "rtctransform"_s, { EventType::rtctransform, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "scroll"_s, { EventType::scroll, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "scrollend"_s, { EventType::scrollend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "securitypolicyviolation"_s, { EventType::securitypolicyviolation, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "seeked"_s, { EventType::seeked, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "seeking"_s, { EventType::seeking, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "select"_s, { EventType::select, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "selectedcandidatepairchange"_s, { EventType::selectedcandidatepairchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "selectend"_s, { EventType::selectend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "selectionchange"_s, { EventType::selectionchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "selectstart"_s, { EventType::selectstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "shippingaddresschange"_s, { EventType::shippingaddresschange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "shippingcontactselected"_s, { EventType::shippingcontactselected, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "shippingmethodselected"_s, { EventType::shippingmethodselected, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "shippingoptionchange"_s, { EventType::shippingoptionchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "show"_s, { EventType::show, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "signalingstatechange"_s, { EventType::signalingstatechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "slotchange"_s, { EventType::slotchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "soundend"_s, { EventType::soundend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "soundstart"_s, { EventType::soundstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "sourceclose"_s, { EventType::sourceclose, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "sourceended"_s, { EventType::sourceended, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "sourceopen"_s, { EventType::sourceopen, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "speechend"_s, { EventType::speechend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "speechstart"_s, { EventType::speechstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "squeeze"_s, { EventType::squeeze, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "squeezeend"_s, { EventType::squeezeend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "squeezestart"_s, { EventType::squeezestart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "stalled"_s, { EventType::stalled, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "start"_s, { EventType::start, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "started"_s, { EventType::started, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "startstreaming"_s, { EventType::startstreaming, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "statechange"_s, { EventType::statechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "stop"_s, { EventType::stop, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "storage"_s, { EventType::storage, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "submit"_s, { EventType::submit, { }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "success"_s, { EventType::success, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "suspend"_s, { EventType::suspend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "textInput"_s, { EventType::textInput, { }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "timeout"_s, { EventType::timeout, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "timeupdate"_s, { EventType::timeupdate, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "toggle"_s, { EventType::toggle, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "tonechange"_s, { EventType::tonechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "touchcancel"_s, { EventType::touchcancel, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "touchend"_s, { EventType::touchend, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "touchforcechange"_s, { EventType::touchforcechange, { EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "touchmove"_s, { EventType::touchmove, { EventCategory::TouchScrollBlocking, EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "touchstart"_s, { EventType::touchstart, { EventCategory::TouchScrollBlocking, EventCategory::TouchRelated, EventCategory::ExtendedTouchRelated, EventCategory::EventTimingEligible }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "track"_s, { EventType::track, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "transitioncancel"_s, { EventType::transitioncancel, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "transitionend"_s, { EventType::transitionend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "transitionrun"_s, { EventType::transitionrun, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "transitionstart"_s, { EventType::transitionstart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "uncapturederror"_s, { EventType::uncapturederror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "unhandledrejection"_s, { EventType::unhandledrejection, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "unload"_s, { EventType::unload, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "unmute"_s, { EventType::unmute, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "update"_s, { EventType::update, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "updateend"_s, { EventType::updateend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "updatefound"_s, { EventType::updatefound, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "updateready"_s, { EventType::updateready, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "updatestart"_s, { EventType::updatestart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "upgradeneeded"_s, { EventType::upgradeneeded, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "validatemerchant"_s, { EventType::validatemerchant, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "versionchange"_s, { EventType::versionchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "visibilitychange"_s, { EventType::visibilitychange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "voiceschanged"_s, { EventType::voiceschanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "volumechange"_s, { EventType::volumechange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "waiting"_s, { EventType::waiting, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "waitingforkey"_s, { EventType::waitingforkey, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webglcontextcreationerror"_s, { EventType::webglcontextcreationerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webglcontextlost"_s, { EventType::webglcontextlost, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webglcontextrestored"_s, { EventType::webglcontextrestored, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitAnimationEnd"_s, { EventType::webkitAnimationEnd, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitAnimationIteration"_s, { EventType::webkitAnimationIteration, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitAnimationStart"_s, { EventType::webkitAnimationStart, { EventCategory::CSSAnimation }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitBeforeTextInserted"_s, { EventType::webkitBeforeTextInserted, { }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "webkitTransitionEnd"_s, { EventType::webkitTransitionEnd, { EventCategory::CSSTransition }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitassociateformcontrols"_s, { EventType::webkitassociateformcontrols, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitautofillrequest"_s, { EventType::webkitautofillrequest, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitbeforeblur"_s, { EventType::webkitbeforeblur, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitbeforefocus"_s, { EventType::webkitbeforefocus, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitbeginfullscreen"_s, { EventType::webkitbeginfullscreen, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitcurrentplaybacktargetiswirelesschanged"_s, { EventType::webkitcurrentplaybacktargetiswirelesschanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitendfullscreen"_s, { EventType::webkitendfullscreen, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitfocusedelementdisconnected"_s, { EventType::webkitfocusedelementdisconnected, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitfullscreenchange"_s, { EventType::webkitfullscreenchange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitfullscreenerror"_s, { EventType::webkitfullscreenerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitkeyadded"_s, { EventType::webkitkeyadded, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitkeyerror"_s, { EventType::webkitkeyerror, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitkeymessage"_s, { EventType::webkitkeymessage, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitmediasessionmetadatachanged"_s, { EventType::webkitmediasessionmetadatachanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitmouseforcechanged"_s, { EventType::webkitmouseforcechanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitmouseforcedown"_s, { EventType::webkitmouseforcedown, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitmouseforceup"_s, { EventType::webkitmouseforceup, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitmouseforcewillbegin"_s, { EventType::webkitmouseforcewillbegin, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitneedkey"_s, { EventType::webkitneedkey, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitnetworkinfochange"_s, { EventType::webkitnetworkinfochange, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitplaybacktargetavailabilitychanged"_s, { EventType::webkitplaybacktargetavailabilitychanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitpresentationmodechanged"_s, { EventType::webkitpresentationmodechanged, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitremovesourcebuffer"_s, { EventType::webkitremovesourcebuffer, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitsourceclose"_s, { EventType::webkitsourceclose, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitsourceended"_s, { EventType::webkitsourceended, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitsourceopen"_s, { EventType::webkitsourceopen, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitsubmit"_s, { EventType::webkitsubmit, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "webkitusertextinput"_s, { EventType::webkitusertextinput, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "wheel"_s, { EventType::wheel, { EventCategory::Wheel }, EventTypeInfo::DefaultEventHandler::Yes } },
        { "write"_s, { EventType::write, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "writeend"_s, { EventType::writeend, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "writestart"_s, { EventType::writestart, { }, EventTypeInfo::DefaultEventHandler::No } },
        { "zoom"_s, { EventType::zoom, { }, EventTypeInfo::DefaultEventHandler::No } },
    })
{ }

std::array<const AtomString, 335> EventNames::allEventNames() const
{
    return { {
        DOMActivateEvent,
        DOMCharacterDataModifiedEvent,
        DOMContentLoadedEvent,
        DOMNodeInsertedEvent,
        DOMNodeInsertedIntoDocumentEvent,
        DOMNodeRemovedEvent,
        DOMNodeRemovedFromDocumentEvent,
        DOMSubtreeModifiedEvent,
        abortEvent,
        activateEvent,
        activeEvent,
        addsourcebufferEvent,
        addstreamEvent,
        addtrackEvent,
        afterprintEvent,
        animationcancelEvent,
        animationendEvent,
        animationiterationEvent,
        animationstartEvent,
        audioendEvent,
        audioprocessEvent,
        audiostartEvent,
        autocompleteEvent,
        autocompleteerrorEvent,
        auxclickEvent,
        backgroundfetchabortEvent,
        backgroundfetchclickEvent,
        backgroundfetchfailEvent,
        backgroundfetchsuccessEvent,
        beforecopyEvent,
        beforecutEvent,
        beforeinputEvent,
        beforeloadEvent,
        beforematchEvent,
        beforepasteEvent,
        beforeprintEvent,
        beforetoggleEvent,
        beforeunloadEvent,
        beginEvent,
        beginEventEvent,
        blockedEvent,
        blurEvent,
        boundaryEvent,
        bufferedamountlowEvent,
        bufferedchangeEvent,
        cachedEvent,
        cancelEvent,
        canplayEvent,
        canplaythroughEvent,
        changeEvent,
        chargingchangeEvent,
        chargingtimechangeEvent,
        checkingEvent,
        clickEvent,
        closeEvent,
        closingEvent,
        commandEvent,
        completeEvent,
        compositionendEvent,
        compositionstartEvent,
        compositionupdateEvent,
        configurationchangeEvent,
        connectEvent,
        connectingEvent,
        connectionstatechangeEvent,
        contentvisibilityautostatechangeEvent,
        contextmenuEvent,
        controllerchangeEvent,
        cookiechangeEvent,
        coordinatorstatechangeEvent,
        copyEvent,
#if ENABLE(APPLE_PAY_COUPON_CODE)
        couponcodechangedEvent,
#endif
        cuechangeEvent,
        currententrychangeEvent,
        cutEvent,
        dataavailableEvent,
        datachannelEvent,
        dblclickEvent,
        dequeueEvent,
        devicechangeEvent,
        devicemotionEvent,
        deviceorientationEvent,
        dischargingtimechangeEvent,
        disconnectEvent,
        disposeEvent,
        downloadingEvent,
        dragEvent,
        dragendEvent,
        dragenterEvent,
        dragleaveEvent,
        dragoverEvent,
        dragstartEvent,
        dropEvent,
        durationchangeEvent,
        emptiedEvent,
        encryptedEvent,
        endEvent,
        endEventEvent,
        endedEvent,
        endstreamingEvent,
        enterEvent,
        enterpictureinpictureEvent,
        errorEvent,
        exitEvent,
        fetchEvent,
        finishEvent,
        focusEvent,
        focusinEvent,
        focusoutEvent,
        formdataEvent,
        fullscreenchangeEvent,
        fullscreenerrorEvent,
        gamepadconnectedEvent,
        gamepaddisconnectedEvent,
        gatheringstatechangeEvent,
        gesturechangeEvent,
        gestureendEvent,
        gesturescrollendEvent,
        gesturescrollstartEvent,
        gesturescrollupdateEvent,
        gesturestartEvent,
        gesturetapEvent,
        gesturetapdownEvent,
        gotpointercaptureEvent,
        hashchangeEvent,
        icecandidateEvent,
        icecandidateerrorEvent,
        iceconnectionstatechangeEvent,
        icegatheringstatechangeEvent,
        immersivechangeEvent,
        immersiveerrorEvent,
        inactiveEvent,
        inputEvent,
        inputsourceschangeEvent,
        installEvent,
        invalidEvent,
        keydownEvent,
        keypressEvent,
        keystatuseschangeEvent,
        keyupEvent,
        languagechangeEvent,
        leavepictureinpictureEvent,
        levelchangeEvent,
        loadEvent,
        loadeddataEvent,
        loadedmetadataEvent,
        loadendEvent,
        loadingEvent,
        loadingdoneEvent,
        loadingerrorEvent,
        loadstartEvent,
        lostpointercaptureEvent,
        markEvent,
        merchantvalidationEvent,
        messageEvent,
        messageerrorEvent,
        mousedownEvent,
        mouseenterEvent,
        mouseleaveEvent,
        mousemoveEvent,
        mouseoutEvent,
        mouseoverEvent,
        mouseupEvent,
        mousewheelEvent,
        muteEvent,
        navigateEvent,
        navigateerrorEvent,
        navigatesuccessEvent,
        negotiationneededEvent,
        nexttrackEvent,
        nomatchEvent,
        notificationclickEvent,
        notificationcloseEvent,
        noupdateEvent,
        obsoleteEvent,
        offlineEvent,
        onlineEvent,
        openEvent,
        orientationchangeEvent,
        pagehideEvent,
        pagerevealEvent,
        pageshowEvent,
        pageswapEvent,
        pasteEvent,
        pauseEvent,
        payerdetailchangeEvent,
        paymentauthorizedEvent,
        paymentmethodchangeEvent,
        paymentmethodselectedEvent,
        playEvent,
        playingEvent,
        pointercancelEvent,
        pointerdownEvent,
        pointerenterEvent,
        pointerleaveEvent,
        pointerlockchangeEvent,
        pointerlockerrorEvent,
        pointermoveEvent,
        pointeroutEvent,
        pointeroverEvent,
        pointerupEvent,
        popstateEvent,
        previoustrackEvent,
        processorerrorEvent,
        progressEvent,
        pushEvent,
        pushsubscriptionchangeEvent,
        qualitychangeEvent,
        ratechangeEvent,
        readystatechangeEvent,
        redrawEvent,
        rejectionhandledEvent,
        releaseEvent,
        removeEvent,
        removesourcebufferEvent,
        removestreamEvent,
        removetrackEvent,
        repeatEvent,
        repeatEventEvent,
        resetEvent,
        resizeEvent,
        resourcetimingbufferfullEvent,
        resultEvent,
        resumeEvent,
        rtctransformEvent,
        scrollEvent,
        scrollendEvent,
        securitypolicyviolationEvent,
        seekedEvent,
        seekingEvent,
        selectEvent,
        selectedcandidatepairchangeEvent,
        selectendEvent,
        selectionchangeEvent,
        selectstartEvent,
        shippingaddresschangeEvent,
        shippingcontactselectedEvent,
        shippingmethodselectedEvent,
        shippingoptionchangeEvent,
        showEvent,
        signalingstatechangeEvent,
        slotchangeEvent,
        soundendEvent,
        soundstartEvent,
        sourcecloseEvent,
        sourceendedEvent,
        sourceopenEvent,
        speechendEvent,
        speechstartEvent,
        squeezeEvent,
        squeezeendEvent,
        squeezestartEvent,
        stalledEvent,
        startEvent,
        startedEvent,
        startstreamingEvent,
        statechangeEvent,
        stopEvent,
        storageEvent,
        submitEvent,
        successEvent,
        suspendEvent,
        textInputEvent,
        timeoutEvent,
        timeupdateEvent,
        toggleEvent,
        tonechangeEvent,
        touchcancelEvent,
        touchendEvent,
        touchforcechangeEvent,
        touchmoveEvent,
        touchstartEvent,
        trackEvent,
        transitioncancelEvent,
        transitionendEvent,
        transitionrunEvent,
        transitionstartEvent,
        uncapturederrorEvent,
        unhandledrejectionEvent,
        unloadEvent,
        unmuteEvent,
        updateEvent,
        updateendEvent,
        updatefoundEvent,
        updatereadyEvent,
        updatestartEvent,
        upgradeneededEvent,
        validatemerchantEvent,
        versionchangeEvent,
        visibilitychangeEvent,
        voiceschangedEvent,
        volumechangeEvent,
        waitingEvent,
        waitingforkeyEvent,
        webglcontextcreationerrorEvent,
        webglcontextlostEvent,
        webglcontextrestoredEvent,
        webkitAnimationEndEvent,
        webkitAnimationIterationEvent,
        webkitAnimationStartEvent,
        webkitBeforeTextInsertedEvent,
        webkitTransitionEndEvent,
        webkitassociateformcontrolsEvent,
        webkitautofillrequestEvent,
        webkitbeforeblurEvent,
        webkitbeforefocusEvent,
        webkitbeginfullscreenEvent,
        webkitcurrentplaybacktargetiswirelesschangedEvent,
        webkitendfullscreenEvent,
        webkitfocusedelementdisconnectedEvent,
        webkitfullscreenchangeEvent,
        webkitfullscreenerrorEvent,
        webkitkeyaddedEvent,
        webkitkeyerrorEvent,
        webkitkeymessageEvent,
        webkitmediasessionmetadatachangedEvent,
        webkitmouseforcechangedEvent,
        webkitmouseforcedownEvent,
        webkitmouseforceupEvent,
        webkitmouseforcewillbeginEvent,
        webkitneedkeyEvent,
        webkitnetworkinfochangeEvent,
        webkitplaybacktargetavailabilitychangedEvent,
        webkitpresentationmodechangedEvent,
        webkitremovesourcebufferEvent,
        webkitsourcecloseEvent,
        webkitsourceendedEvent,
        webkitsourceopenEvent,
        webkitsubmitEvent,
        webkitusertextinputEvent,
        wheelEvent,
        writeEvent,
        writeendEvent,
        writestartEvent,
        zoomEvent,
    } };
}

static constexpr SortedArraySet eventHandlerAttributeNameSet { WTF::toArray<ComparableASCIILiteral>({
    "onabort"_s,
    "onactivate"_s,
    "onactive"_s,
    "onaddsourcebuffer"_s,
    "onaddstream"_s,
    "onaddtrack"_s,
    "onafterprint"_s,
    "onanimationcancel"_s,
    "onanimationend"_s,
    "onanimationiteration"_s,
    "onanimationstart"_s,
    "onaudioend"_s,
    "onaudioprocess"_s,
    "onaudiostart"_s,
    "onautocomplete"_s,
    "onautocompleteerror"_s,
    "onauxclick"_s,
    "onbackgroundfetchabort"_s,
    "onbackgroundfetchclick"_s,
    "onbackgroundfetchfail"_s,
    "onbackgroundfetchsuccess"_s,
    "onbeforecopy"_s,
    "onbeforecut"_s,
    "onbeforeinput"_s,
    "onbeforeload"_s,
    "onbeforematch"_s,
    "onbeforepaste"_s,
    "onbeforeprint"_s,
    "onbeforetoggle"_s,
    "onbeforeunload"_s,
    "onbegin"_s,
    "onbeginevent"_s,
    "onblocked"_s,
    "onblur"_s,
    "onboundary"_s,
    "onbufferedamountlow"_s,
    "onbufferedchange"_s,
    "oncached"_s,
    "oncancel"_s,
    "oncanplay"_s,
    "oncanplaythrough"_s,
    "onchange"_s,
    "onchargingchange"_s,
    "onchargingtimechange"_s,
    "onchecking"_s,
    "onclick"_s,
    "onclose"_s,
    "onclosing"_s,
    "oncommand"_s,
    "oncomplete"_s,
    "oncompositionend"_s,
    "oncompositionstart"_s,
    "oncompositionupdate"_s,
    "onconfigurationchange"_s,
    "onconnect"_s,
    "onconnecting"_s,
    "onconnectionstatechange"_s,
    "oncontentvisibilityautostatechange"_s,
    "oncontextmenu"_s,
    "oncontrollerchange"_s,
    "oncookiechange"_s,
    "oncoordinatorstatechange"_s,
    "oncopy"_s,
#if ENABLE(APPLE_PAY_COUPON_CODE)
    "oncouponcodechanged"_s,
#endif
    "oncuechange"_s,
    "oncurrententrychange"_s,
    "oncut"_s,
    "ondataavailable"_s,
    "ondatachannel"_s,
    "ondblclick"_s,
    "ondequeue"_s,
    "ondevicechange"_s,
    "ondevicemotion"_s,
    "ondeviceorientation"_s,
    "ondischargingtimechange"_s,
    "ondisconnect"_s,
    "ondispose"_s,
    "ondomactivate"_s,
    "ondomcharacterdatamodified"_s,
    "ondomcontentloaded"_s,
    "ondomnodeinserted"_s,
    "ondomnodeinsertedintodocument"_s,
    "ondomnoderemoved"_s,
    "ondomnoderemovedfromdocument"_s,
    "ondomsubtreemodified"_s,
    "ondownloading"_s,
    "ondrag"_s,
    "ondragend"_s,
    "ondragenter"_s,
    "ondragleave"_s,
    "ondragover"_s,
    "ondragstart"_s,
    "ondrop"_s,
    "ondurationchange"_s,
    "onemptied"_s,
    "onencrypted"_s,
    "onend"_s,
    "onended"_s,
    "onendevent"_s,
    "onendstreaming"_s,
    "onenter"_s,
    "onenterpictureinpicture"_s,
    "onerror"_s,
    "onexit"_s,
    "onfetch"_s,
    "onfinish"_s,
    "onfocus"_s,
    "onfocusin"_s,
    "onfocusout"_s,
    "onformdata"_s,
    "onfullscreenchange"_s,
    "onfullscreenerror"_s,
    "ongamepadconnected"_s,
    "ongamepaddisconnected"_s,
    "ongatheringstatechange"_s,
    "ongesturechange"_s,
    "ongestureend"_s,
    "ongesturescrollend"_s,
    "ongesturescrollstart"_s,
    "ongesturescrollupdate"_s,
    "ongesturestart"_s,
    "ongesturetap"_s,
    "ongesturetapdown"_s,
    "ongotpointercapture"_s,
    "onhashchange"_s,
    "onicecandidate"_s,
    "onicecandidateerror"_s,
    "oniceconnectionstatechange"_s,
    "onicegatheringstatechange"_s,
    "onimmersivechange"_s,
    "onimmersiveerror"_s,
    "oninactive"_s,
    "oninput"_s,
    "oninputsourceschange"_s,
    "oninstall"_s,
    "oninvalid"_s,
    "onkeydown"_s,
    "onkeypress"_s,
    "onkeystatuseschange"_s,
    "onkeyup"_s,
    "onlanguagechange"_s,
    "onleavepictureinpicture"_s,
    "onlevelchange"_s,
    "onload"_s,
    "onloadeddata"_s,
    "onloadedmetadata"_s,
    "onloadend"_s,
    "onloading"_s,
    "onloadingdone"_s,
    "onloadingerror"_s,
    "onloadstart"_s,
    "onlostpointercapture"_s,
    "onmark"_s,
    "onmerchantvalidation"_s,
    "onmessage"_s,
    "onmessageerror"_s,
    "onmousedown"_s,
    "onmouseenter"_s,
    "onmouseleave"_s,
    "onmousemove"_s,
    "onmouseout"_s,
    "onmouseover"_s,
    "onmouseup"_s,
    "onmousewheel"_s,
    "onmute"_s,
    "onnavigate"_s,
    "onnavigateerror"_s,
    "onnavigatesuccess"_s,
    "onnegotiationneeded"_s,
    "onnexttrack"_s,
    "onnomatch"_s,
    "onnotificationclick"_s,
    "onnotificationclose"_s,
    "onnoupdate"_s,
    "onobsolete"_s,
    "onoffline"_s,
    "ononline"_s,
    "onopen"_s,
    "onorientationchange"_s,
    "onpagehide"_s,
    "onpagereveal"_s,
    "onpageshow"_s,
    "onpageswap"_s,
    "onpaste"_s,
    "onpause"_s,
    "onpayerdetailchange"_s,
    "onpaymentauthorized"_s,
    "onpaymentmethodchange"_s,
    "onpaymentmethodselected"_s,
    "onplay"_s,
    "onplaying"_s,
    "onpointercancel"_s,
    "onpointerdown"_s,
    "onpointerenter"_s,
    "onpointerleave"_s,
    "onpointerlockchange"_s,
    "onpointerlockerror"_s,
    "onpointermove"_s,
    "onpointerout"_s,
    "onpointerover"_s,
    "onpointerup"_s,
    "onpopstate"_s,
    "onprevioustrack"_s,
    "onprocessorerror"_s,
    "onprogress"_s,
    "onpush"_s,
    "onpushsubscriptionchange"_s,
    "onqualitychange"_s,
    "onratechange"_s,
    "onreadystatechange"_s,
    "onredraw"_s,
    "onrejectionhandled"_s,
    "onrelease"_s,
    "onremove"_s,
    "onremovesourcebuffer"_s,
    "onremovestream"_s,
    "onremovetrack"_s,
    "onrepeat"_s,
    "onrepeatevent"_s,
    "onreset"_s,
    "onresize"_s,
    "onresourcetimingbufferfull"_s,
    "onresult"_s,
    "onresume"_s,
    "onrtctransform"_s,
    "onscroll"_s,
    "onscrollend"_s,
    "onsecuritypolicyviolation"_s,
    "onseeked"_s,
    "onseeking"_s,
    "onselect"_s,
    "onselectedcandidatepairchange"_s,
    "onselectend"_s,
    "onselectionchange"_s,
    "onselectstart"_s,
    "onshippingaddresschange"_s,
    "onshippingcontactselected"_s,
    "onshippingmethodselected"_s,
    "onshippingoptionchange"_s,
    "onshow"_s,
    "onsignalingstatechange"_s,
    "onslotchange"_s,
    "onsoundend"_s,
    "onsoundstart"_s,
    "onsourceclose"_s,
    "onsourceended"_s,
    "onsourceopen"_s,
    "onspeechend"_s,
    "onspeechstart"_s,
    "onsqueeze"_s,
    "onsqueezeend"_s,
    "onsqueezestart"_s,
    "onstalled"_s,
    "onstart"_s,
    "onstarted"_s,
    "onstartstreaming"_s,
    "onstatechange"_s,
    "onstop"_s,
    "onstorage"_s,
    "onsubmit"_s,
    "onsuccess"_s,
    "onsuspend"_s,
    "ontextinput"_s,
    "ontimeout"_s,
    "ontimeupdate"_s,
    "ontoggle"_s,
    "ontonechange"_s,
    "ontouchcancel"_s,
    "ontouchend"_s,
    "ontouchforcechange"_s,
    "ontouchmove"_s,
    "ontouchstart"_s,
    "ontrack"_s,
    "ontransitioncancel"_s,
    "ontransitionend"_s,
    "ontransitionrun"_s,
    "ontransitionstart"_s,
    "onuncapturederror"_s,
    "onunhandledrejection"_s,
    "onunload"_s,
    "onunmute"_s,
    "onupdate"_s,
    "onupdateend"_s,
    "onupdatefound"_s,
    "onupdateready"_s,
    "onupdatestart"_s,
    "onupgradeneeded"_s,
    "onvalidatemerchant"_s,
    "onversionchange"_s,
    "onvisibilitychange"_s,
    "onvoiceschanged"_s,
    "onvolumechange"_s,
    "onwaiting"_s,
    "onwaitingforkey"_s,
    "onwebglcontextcreationerror"_s,
    "onwebglcontextlost"_s,
    "onwebglcontextrestored"_s,
    "onwebkitanimationend"_s,
    "onwebkitanimationiteration"_s,
    "onwebkitanimationstart"_s,
    "onwebkitassociateformcontrols"_s,
    "onwebkitautofillrequest"_s,
    "onwebkitbeforeblur"_s,
    "onwebkitbeforefocus"_s,
    "onwebkitbeforetextinserted"_s,
    "onwebkitbeginfullscreen"_s,
    "onwebkitcurrentplaybacktargetiswirelesschanged"_s,
    "onwebkitendfullscreen"_s,
    "onwebkitfocusedelementdisconnected"_s,
    "onwebkitfullscreenchange"_s,
    "onwebkitfullscreenerror"_s,
    "onwebkitkeyadded"_s,
    "onwebkitkeyerror"_s,
    "onwebkitkeymessage"_s,
    "onwebkitmediasessionmetadatachanged"_s,
    "onwebkitmouseforcechanged"_s,
    "onwebkitmouseforcedown"_s,
    "onwebkitmouseforceup"_s,
    "onwebkitmouseforcewillbegin"_s,
    "onwebkitneedkey"_s,
    "onwebkitnetworkinfochange"_s,
    "onwebkitplaybacktargetavailabilitychanged"_s,
    "onwebkitpresentationmodechanged"_s,
    "onwebkitremovesourcebuffer"_s,
    "onwebkitsourceclose"_s,
    "onwebkitsourceended"_s,
    "onwebkitsourceopen"_s,
    "onwebkitsubmit"_s,
    "onwebkittransitionend"_s,
    "onwebkitusertextinput"_s,
    "onwheel"_s,
    "onwrite"_s,
    "onwriteend"_s,
    "onwritestart"_s,
    "onzoom"_s,
}) };

bool isEventHandlerAttributeName(StringView name)
{
    return eventHandlerAttributeNameSet.contains(name);
}

static constexpr std::array<const AtomString EventNames::*, 335> eventStringInEventNames {
    &EventNames::DOMActivateEvent,
    &EventNames::DOMCharacterDataModifiedEvent,
    &EventNames::DOMContentLoadedEvent,
    &EventNames::DOMNodeInsertedEvent,
    &EventNames::DOMNodeInsertedIntoDocumentEvent,
    &EventNames::DOMNodeRemovedEvent,
    &EventNames::DOMNodeRemovedFromDocumentEvent,
    &EventNames::DOMSubtreeModifiedEvent,
    &EventNames::abortEvent,
    &EventNames::activateEvent,
    &EventNames::activeEvent,
    &EventNames::addsourcebufferEvent,
    &EventNames::addstreamEvent,
    &EventNames::addtrackEvent,
    &EventNames::afterprintEvent,
    &EventNames::animationcancelEvent,
    &EventNames::animationendEvent,
    &EventNames::animationiterationEvent,
    &EventNames::animationstartEvent,
    &EventNames::audioendEvent,
    &EventNames::audioprocessEvent,
    &EventNames::audiostartEvent,
    &EventNames::autocompleteEvent,
    &EventNames::autocompleteerrorEvent,
    &EventNames::auxclickEvent,
    &EventNames::backgroundfetchabortEvent,
    &EventNames::backgroundfetchclickEvent,
    &EventNames::backgroundfetchfailEvent,
    &EventNames::backgroundfetchsuccessEvent,
    &EventNames::beforecopyEvent,
    &EventNames::beforecutEvent,
    &EventNames::beforeinputEvent,
    &EventNames::beforeloadEvent,
    &EventNames::beforematchEvent,
    &EventNames::beforepasteEvent,
    &EventNames::beforeprintEvent,
    &EventNames::beforetoggleEvent,
    &EventNames::beforeunloadEvent,
    &EventNames::beginEvent,
    &EventNames::beginEventEvent,
    &EventNames::blockedEvent,
    &EventNames::blurEvent,
    &EventNames::boundaryEvent,
    &EventNames::bufferedamountlowEvent,
    &EventNames::bufferedchangeEvent,
    &EventNames::cachedEvent,
    &EventNames::cancelEvent,
    &EventNames::canplayEvent,
    &EventNames::canplaythroughEvent,
    &EventNames::changeEvent,
    &EventNames::chargingchangeEvent,
    &EventNames::chargingtimechangeEvent,
    &EventNames::checkingEvent,
    &EventNames::clickEvent,
    &EventNames::closeEvent,
    &EventNames::closingEvent,
    &EventNames::commandEvent,
    &EventNames::completeEvent,
    &EventNames::compositionendEvent,
    &EventNames::compositionstartEvent,
    &EventNames::compositionupdateEvent,
    &EventNames::configurationchangeEvent,
    &EventNames::connectEvent,
    &EventNames::connectingEvent,
    &EventNames::connectionstatechangeEvent,
    &EventNames::contentvisibilityautostatechangeEvent,
    &EventNames::contextmenuEvent,
    &EventNames::controllerchangeEvent,
    &EventNames::cookiechangeEvent,
    &EventNames::coordinatorstatechangeEvent,
    &EventNames::copyEvent,
#if ENABLE(APPLE_PAY_COUPON_CODE)
    &EventNames::couponcodechangedEvent,
#endif
    &EventNames::cuechangeEvent,
    &EventNames::currententrychangeEvent,
    &EventNames::cutEvent,
    &EventNames::dataavailableEvent,
    &EventNames::datachannelEvent,
    &EventNames::dblclickEvent,
    &EventNames::dequeueEvent,
    &EventNames::devicechangeEvent,
    &EventNames::devicemotionEvent,
    &EventNames::deviceorientationEvent,
    &EventNames::dischargingtimechangeEvent,
    &EventNames::disconnectEvent,
    &EventNames::disposeEvent,
    &EventNames::downloadingEvent,
    &EventNames::dragEvent,
    &EventNames::dragendEvent,
    &EventNames::dragenterEvent,
    &EventNames::dragleaveEvent,
    &EventNames::dragoverEvent,
    &EventNames::dragstartEvent,
    &EventNames::dropEvent,
    &EventNames::durationchangeEvent,
    &EventNames::emptiedEvent,
    &EventNames::encryptedEvent,
    &EventNames::endEvent,
    &EventNames::endEventEvent,
    &EventNames::endedEvent,
    &EventNames::endstreamingEvent,
    &EventNames::enterEvent,
    &EventNames::enterpictureinpictureEvent,
    &EventNames::errorEvent,
    &EventNames::exitEvent,
    &EventNames::fetchEvent,
    &EventNames::finishEvent,
    &EventNames::focusEvent,
    &EventNames::focusinEvent,
    &EventNames::focusoutEvent,
    &EventNames::formdataEvent,
    &EventNames::fullscreenchangeEvent,
    &EventNames::fullscreenerrorEvent,
    &EventNames::gamepadconnectedEvent,
    &EventNames::gamepaddisconnectedEvent,
    &EventNames::gatheringstatechangeEvent,
    &EventNames::gesturechangeEvent,
    &EventNames::gestureendEvent,
    &EventNames::gesturescrollendEvent,
    &EventNames::gesturescrollstartEvent,
    &EventNames::gesturescrollupdateEvent,
    &EventNames::gesturestartEvent,
    &EventNames::gesturetapEvent,
    &EventNames::gesturetapdownEvent,
    &EventNames::gotpointercaptureEvent,
    &EventNames::hashchangeEvent,
    &EventNames::icecandidateEvent,
    &EventNames::icecandidateerrorEvent,
    &EventNames::iceconnectionstatechangeEvent,
    &EventNames::icegatheringstatechangeEvent,
    &EventNames::immersivechangeEvent,
    &EventNames::immersiveerrorEvent,
    &EventNames::inactiveEvent,
    &EventNames::inputEvent,
    &EventNames::inputsourceschangeEvent,
    &EventNames::installEvent,
    &EventNames::invalidEvent,
    &EventNames::keydownEvent,
    &EventNames::keypressEvent,
    &EventNames::keystatuseschangeEvent,
    &EventNames::keyupEvent,
    &EventNames::languagechangeEvent,
    &EventNames::leavepictureinpictureEvent,
    &EventNames::levelchangeEvent,
    &EventNames::loadEvent,
    &EventNames::loadeddataEvent,
    &EventNames::loadedmetadataEvent,
    &EventNames::loadendEvent,
    &EventNames::loadingEvent,
    &EventNames::loadingdoneEvent,
    &EventNames::loadingerrorEvent,
    &EventNames::loadstartEvent,
    &EventNames::lostpointercaptureEvent,
    &EventNames::markEvent,
    &EventNames::merchantvalidationEvent,
    &EventNames::messageEvent,
    &EventNames::messageerrorEvent,
    &EventNames::mousedownEvent,
    &EventNames::mouseenterEvent,
    &EventNames::mouseleaveEvent,
    &EventNames::mousemoveEvent,
    &EventNames::mouseoutEvent,
    &EventNames::mouseoverEvent,
    &EventNames::mouseupEvent,
    &EventNames::mousewheelEvent,
    &EventNames::muteEvent,
    &EventNames::navigateEvent,
    &EventNames::navigateerrorEvent,
    &EventNames::navigatesuccessEvent,
    &EventNames::negotiationneededEvent,
    &EventNames::nexttrackEvent,
    &EventNames::nomatchEvent,
    &EventNames::notificationclickEvent,
    &EventNames::notificationcloseEvent,
    &EventNames::noupdateEvent,
    &EventNames::obsoleteEvent,
    &EventNames::offlineEvent,
    &EventNames::onlineEvent,
    &EventNames::openEvent,
    &EventNames::orientationchangeEvent,
    &EventNames::pagehideEvent,
    &EventNames::pagerevealEvent,
    &EventNames::pageshowEvent,
    &EventNames::pageswapEvent,
    &EventNames::pasteEvent,
    &EventNames::pauseEvent,
    &EventNames::payerdetailchangeEvent,
    &EventNames::paymentauthorizedEvent,
    &EventNames::paymentmethodchangeEvent,
    &EventNames::paymentmethodselectedEvent,
    &EventNames::playEvent,
    &EventNames::playingEvent,
    &EventNames::pointercancelEvent,
    &EventNames::pointerdownEvent,
    &EventNames::pointerenterEvent,
    &EventNames::pointerleaveEvent,
    &EventNames::pointerlockchangeEvent,
    &EventNames::pointerlockerrorEvent,
    &EventNames::pointermoveEvent,
    &EventNames::pointeroutEvent,
    &EventNames::pointeroverEvent,
    &EventNames::pointerupEvent,
    &EventNames::popstateEvent,
    &EventNames::previoustrackEvent,
    &EventNames::processorerrorEvent,
    &EventNames::progressEvent,
    &EventNames::pushEvent,
    &EventNames::pushsubscriptionchangeEvent,
    &EventNames::qualitychangeEvent,
    &EventNames::ratechangeEvent,
    &EventNames::readystatechangeEvent,
    &EventNames::redrawEvent,
    &EventNames::rejectionhandledEvent,
    &EventNames::releaseEvent,
    &EventNames::removeEvent,
    &EventNames::removesourcebufferEvent,
    &EventNames::removestreamEvent,
    &EventNames::removetrackEvent,
    &EventNames::repeatEvent,
    &EventNames::repeatEventEvent,
    &EventNames::resetEvent,
    &EventNames::resizeEvent,
    &EventNames::resourcetimingbufferfullEvent,
    &EventNames::resultEvent,
    &EventNames::resumeEvent,
    &EventNames::rtctransformEvent,
    &EventNames::scrollEvent,
    &EventNames::scrollendEvent,
    &EventNames::securitypolicyviolationEvent,
    &EventNames::seekedEvent,
    &EventNames::seekingEvent,
    &EventNames::selectEvent,
    &EventNames::selectedcandidatepairchangeEvent,
    &EventNames::selectendEvent,
    &EventNames::selectionchangeEvent,
    &EventNames::selectstartEvent,
    &EventNames::shippingaddresschangeEvent,
    &EventNames::shippingcontactselectedEvent,
    &EventNames::shippingmethodselectedEvent,
    &EventNames::shippingoptionchangeEvent,
    &EventNames::showEvent,
    &EventNames::signalingstatechangeEvent,
    &EventNames::slotchangeEvent,
    &EventNames::soundendEvent,
    &EventNames::soundstartEvent,
    &EventNames::sourcecloseEvent,
    &EventNames::sourceendedEvent,
    &EventNames::sourceopenEvent,
    &EventNames::speechendEvent,
    &EventNames::speechstartEvent,
    &EventNames::squeezeEvent,
    &EventNames::squeezeendEvent,
    &EventNames::squeezestartEvent,
    &EventNames::stalledEvent,
    &EventNames::startEvent,
    &EventNames::startedEvent,
    &EventNames::startstreamingEvent,
    &EventNames::statechangeEvent,
    &EventNames::stopEvent,
    &EventNames::storageEvent,
    &EventNames::submitEvent,
    &EventNames::successEvent,
    &EventNames::suspendEvent,
    &EventNames::textInputEvent,
    &EventNames::timeoutEvent,
    &EventNames::timeupdateEvent,
    &EventNames::toggleEvent,
    &EventNames::tonechangeEvent,
    &EventNames::touchcancelEvent,
    &EventNames::touchendEvent,
    &EventNames::touchforcechangeEvent,
    &EventNames::touchmoveEvent,
    &EventNames::touchstartEvent,
    &EventNames::trackEvent,
    &EventNames::transitioncancelEvent,
    &EventNames::transitionendEvent,
    &EventNames::transitionrunEvent,
    &EventNames::transitionstartEvent,
    &EventNames::uncapturederrorEvent,
    &EventNames::unhandledrejectionEvent,
    &EventNames::unloadEvent,
    &EventNames::unmuteEvent,
    &EventNames::updateEvent,
    &EventNames::updateendEvent,
    &EventNames::updatefoundEvent,
    &EventNames::updatereadyEvent,
    &EventNames::updatestartEvent,
    &EventNames::upgradeneededEvent,
    &EventNames::validatemerchantEvent,
    &EventNames::versionchangeEvent,
    &EventNames::visibilitychangeEvent,
    &EventNames::voiceschangedEvent,
    &EventNames::volumechangeEvent,
    &EventNames::waitingEvent,
    &EventNames::waitingforkeyEvent,
    &EventNames::webglcontextcreationerrorEvent,
    &EventNames::webglcontextlostEvent,
    &EventNames::webglcontextrestoredEvent,
    &EventNames::webkitAnimationEndEvent,
    &EventNames::webkitAnimationIterationEvent,
    &EventNames::webkitAnimationStartEvent,
    &EventNames::webkitBeforeTextInsertedEvent,
    &EventNames::webkitTransitionEndEvent,
    &EventNames::webkitassociateformcontrolsEvent,
    &EventNames::webkitautofillrequestEvent,
    &EventNames::webkitbeforeblurEvent,
    &EventNames::webkitbeforefocusEvent,
    &EventNames::webkitbeginfullscreenEvent,
    &EventNames::webkitcurrentplaybacktargetiswirelesschangedEvent,
    &EventNames::webkitendfullscreenEvent,
    &EventNames::webkitfocusedelementdisconnectedEvent,
    &EventNames::webkitfullscreenchangeEvent,
    &EventNames::webkitfullscreenerrorEvent,
    &EventNames::webkitkeyaddedEvent,
    &EventNames::webkitkeyerrorEvent,
    &EventNames::webkitkeymessageEvent,
    &EventNames::webkitmediasessionmetadatachangedEvent,
    &EventNames::webkitmouseforcechangedEvent,
    &EventNames::webkitmouseforcedownEvent,
    &EventNames::webkitmouseforceupEvent,
    &EventNames::webkitmouseforcewillbeginEvent,
    &EventNames::webkitneedkeyEvent,
    &EventNames::webkitnetworkinfochangeEvent,
    &EventNames::webkitplaybacktargetavailabilitychangedEvent,
    &EventNames::webkitpresentationmodechangedEvent,
    &EventNames::webkitremovesourcebufferEvent,
    &EventNames::webkitsourcecloseEvent,
    &EventNames::webkitsourceendedEvent,
    &EventNames::webkitsourceopenEvent,
    &EventNames::webkitsubmitEvent,
    &EventNames::webkitusertextinputEvent,
    &EventNames::wheelEvent,
    &EventNames::writeEvent,
    &EventNames::writeendEvent,
    &EventNames::writestartEvent,
    &EventNames::zoomEvent,
};

std::unique_ptr<ThreadGlobalSlot> EventNames::createThreadGlobalSlot()
{
    return create();
}

const AtomString& EventNames::eventNameFromEventType(EventType type) const {
    auto typeAsIndex = static_cast<size_t>(type) - 1;
    return this->*(eventStringInEventNames[typeAsIndex]);
}

} // namespace WebCore
