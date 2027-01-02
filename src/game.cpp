#include "game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "log.hpp"
#include "sounds.hpp"
#ifdef HV_STEAM
#include "steam.hpp"
#endif

using il2cpp::invoke;

namespace game {
namespace {

constexpr auto kCore = "UnityEngine.CoreModule";
constexpr auto kGame = "Assembly-CSharp";
constexpr int kAlignCenter = 514, kAlignTopLeft = 257;

using M = MethodInfo const*;
using F = FieldInfo*;
using C = Il2CppClass*;

M goCreatePrimitive, goGetTransform, goGetComponent, goSetLayer, objDestroy, trGetPos, trGetRot,
    trSetPos, trSetRot, trSetScale, rendererGetMaterial, materialSetColor, netInRoom, netIsPrivate,
    netGameMode, netRoomName, playerUpdate, componentGetTransform;
F cachedPtr, netInstance, taggerInstance, leftHandField, rightHandField, pollerInstance, leftGrabField,
    rightGrabField, xField, yField, aField, bField, headField;
C goClass, rendererClass, colliderClass;

M shaderFind, materialSetShader, goCtor, goAddComponent, goSetActive, layerFromName, dontDestroy;
M tmpSetText, tmpSetAlignment, tmpSetColor, tmpSetAutoSize, tmpSetMinSize, tmpSetFontSize, rectSetSize;
M playerInstance, playerController, playerTeleport, playerBody, bodyGetVel, bodySetVel, playerTurn, playerTouching, playerScale,
    physicsRaycast, tagVibrate, netLeave, timeSetScale, skySet, skyStep, skyClear, skyWeather,
    skyClearWeather, fogActive, fogDefaults, fogSet, fogCopy, lightSet, cameraMain, cameraGetFar,
    cameraSetFar, listenerVolume, rateGet, rateSet, rateList, clipCreate, clipSetData, sourcePlay;
std::array<M, 3> qualityGet, qualitySet;
std::array<F, 5> tuneField;
M playerSlip, bodySetCollisions;
F realTimeField, frozenField, layersField, leftTriggerField, rightTriggerField, leftStickField, rightStickField,
    skyInstance, lightInstance, lightField;
M rigPost;
F localRig, rigTeleportField, mapTarget, mapTwist, mapShift, rigCreator;
M playerActor;
std::array<F, 3> rigParts;
C rigClass;
M handSound, netRecorder, micGetOn, micSetOn, micRestart, micSetEcho, micGetRate, micSetRate, micGetBits, micSetBits,
    micSetSource, micSetClip, micSetLoop;
C webRequestClass, downloadHandlerClass, multimediaClass, downloadAudioClass;
M webGet, webSend, webIsDone, webGetError, webGetHandler, webDispose, dhText, audioGetClip, audioGetContent, clipLength;
M bendUpdate, bendTrack, trSetLocalRot;
F bendPlayer, bendCan, bendUsing, bendBody, bendStart, bendLeft, bendRight, bendShoulders;
enum { kNotYet, kHooked, kFailed } rigHook = kNotYet;
C tmpClass, rigidbodyClass, audioSourceClass;
M materialCtor, materialTexture, materialQueue, rendererSetMaterial, rendererOrder, colorSpace;
M meshCtor, meshAt, meshUv, meshColor, meshColor32, meshTriangles, meshSetTriangles, meshDynamic, filterMesh;
M textureCtor, texturePixels, texturePixelsLevel, textureColors, textureRaw, textureApply, textureApply2;
C materialClass, meshRendererClass, filterClass, meshClass, textureClass, vec3Class, vec2Class, colorClass, color32Class, intClass, byteClass;
bool panelReady = false;
M trSetParent, trSetLocalPos, trGetLossyScale, trFind, trGetParent, trChildCount, trGetChild, goFind, goGetActive,
    objName, componentGetObject, behaviourSetEnabled, rendererSetEnabled, rendererGetShared, rigActiveBody, sourceSetVolume;
M findAll3, findAll2, findAll1;
std::array<F, 7> boneFields;
F rigColor, cosmeticsField, rigCamera, rigBodyRenderer, voiceField, ambienceSources;
C bendClass, voiceClass, ambienceClass;
bool monkeyHidden = false;
C shotClass, catchClass, throwClass, growingClass;
F poolsInstance, shotKnock, dockField, rightThrows, throwPrefab, throwIndex;
M isHost, sendTag, tagGame, netMe, tagHas, tagInfect, tagIt;
F tagField, tagItField, tagList, tagWaiting, tagFrom, tagWait;
Il2CppClass *tagClass, *rankedClass;
M getHeld, setHeld, trackShot, sendShot, itemOfThrow, itemOfGround, itemAllowed, loadItem;
F itemsField;
M goGetTag, poolThere, poolTake, poolPut, shotLaunch;
M rigPerson, netRef, photonActor;
C punPlayer;
M photonMe, photonOthers, photonRoom, roomPlayer, playerNotes, playerSetNotes, tableCtor, tableGet, tableSet;
C tableClass, playerClass;
F playerNotesField;
M setMyNotes;
constexpr auto kNote = "HyperViper";
M getCosmetics, photonName, photonPing, physicsGravity, timeGetScale;
C windClass;

bool isAlive(Il2CppObject* o) {
    if (!o) return false;
    void* native = nullptr;
    il2cpp::readField(o, cachedPtr, &native);
    return native != nullptr;
}

template <class T>
void* arg(T& v) { return &v; }
inline void* arg(Il2CppObject*& v) { return v; }

template <class... T>
Il2CppObject* call(M m, Il2CppObject* self, T... values) {
    void* args[sizeof...(T) + 1]{arg(values)...};
    return m ? invoke(m, self, args).value : nullptr;
}
template <class R, class... T>
std::optional<R> get(M m, Il2CppObject* self, T... values) {
    auto* boxed = call(m, self, values...);
    if (!boxed) return std::nullopt;
    return *static_cast<R*>(il2cpp::unboxRaw(boxed));
}
template <class T>
T field(Il2CppObject* o, F f, T fallback = {}) {
    if (o && f) il2cpp::readField(o, f, &fallback);
    return fallback;
}

Il2CppObject* singleton(F f) {
    auto* o = il2cpp::readStaticObject(f);
    return isAlive(o) ? o : nullptr;
}
Il2CppObject* player() {
    auto* p = call(playerInstance, nullptr);
    return isAlive(p) ? p : nullptr;
}
Il2CppObject* body() {
    auto* p = player();
    auto* b = p ? call(playerBody, p) : nullptr;
    return isAlive(b) ? b : nullptr;
}
Il2CppObject* camera() {
    auto* c = call(cameraMain, nullptr);
    return isAlive(c) ? c : nullptr;
}

std::optional<Pose> poseOf(Il2CppObject* transform) {
    if (!isAlive(transform)) return std::nullopt;
    auto pos = get<Vec3>(trGetPos, transform);
    auto rot = get<Quat>(trGetRot, transform);
    if (!pos || !rot) return std::nullopt;
    return Pose{*pos, *rot};
}

void destroyObject(Il2CppObject* o) {
    if (isAlive(o)) call(objDestroy, nullptr, o);
}

int platformLayer() {
    int layer = get<int>(layerFromName, nullptr, il2cpp::newString("BuilderProp")).value_or(0);
    return layer < 0 ? 0 : layer;
}

Il2CppObject* findShader(std::initializer_list<char const*> names) {
    for (auto* n : names)
        if (auto* s = call(shaderFind, nullptr, il2cpp::newString(n)); isAlive(s)) return s;
    return nullptr;
}
template <class T>
void fill(Il2CppObject* array, std::vector<T> const& from) { std::memcpy(il2cpp::arrayData(array), from.data(), from.size() * sizeof(T)); }

void findNotes(C player) {
    using il2cpp::findAnyMethod;
    playerNotes = findAnyMethod(player, "get_CustomProperties", 0);
    if (!playerNotes) playerNotesField = il2cpp::findField(player, "<CustomProperties>k__BackingField");
    playerSetNotes = findAnyMethod(player, "SetCustomProperties", 3);
}
void findTable(C table) {
    using il2cpp::findMethod;
    tableClass = table;
    tableCtor = findMethod(table, ".ctor");
    tableGet = findMethod(table, "get_Item", {"System.Object"});
    tableSet = findMethod(table, "set_Item", {"System.Object", "System.Object"});
    if (!tableSet) tableSet = il2cpp::findAnyMethod(table, "Add", 2);
}
bool findPanel() {
    using il2cpp::findClass, il2cpp::findMethod;
    constexpr auto INT = "System.Int32", BOOL = "System.Boolean";
    bool ok = shaderFind && goCtor && goAddComponent && goSetActive && dontDestroy;
    auto need = [&ok](auto& slot, auto* found) { slot = found; ok = ok && found; };
    auto unity = [](char const* name) { return findClass(kCore, "UnityEngine", name); };
    need(meshRendererClass, unity("MeshRenderer"));
    need(filterClass, unity("MeshFilter"));
    need(meshClass, unity("Mesh"));
    need(textureClass, unity("Texture2D"));
    need(materialClass, unity("Material"));
    need(vec3Class, unity("Vector3"));
    need(vec2Class, unity("Vector2"));
    need(colorClass, unity("Color"));
    need(color32Class, unity("Color32"));
    need(intClass, findClass("mscorlib", "System", "Int32"));
    byteClass = findClass("mscorlib", "System", "Byte");
    need(materialCtor, findMethod(materialClass, ".ctor", {"UnityEngine.Shader"}));
    need(materialTexture, findMethod(materialClass, "set_mainTexture", {"UnityEngine.Texture"}));
    materialQueue = findMethod(materialClass, "set_renderQueue", {INT});
    rendererSetMaterial = findMethod(rendererClass, "set_sharedMaterial", {"UnityEngine.Material"});
    if (!rendererSetMaterial) need(rendererSetMaterial, findMethod(rendererClass, "set_material", {"UnityEngine.Material"}));
    rendererOrder = findMethod(rendererClass, "set_sortingOrder", {INT});
    need(meshCtor, findMethod(meshClass, ".ctor"));
    need(meshAt, findMethod(meshClass, "set_vertices", {"UnityEngine.Vector3[]"}));
    need(meshUv, findMethod(meshClass, "set_uv", {"UnityEngine.Vector2[]"}));
    meshColor = findMethod(meshClass, "set_colors", {"UnityEngine.Color[]"});
    meshColor32 = findMethod(meshClass, "set_colors32", {"UnityEngine.Color32[]"});
    meshTriangles = findMethod(meshClass, "set_triangles", {"System.Int32[]"});
    if (!meshTriangles) meshSetTriangles = findMethod(meshClass, "SetTriangles", {"System.Int32[]", INT});
    ok = ok && (meshColor || meshColor32) && (meshTriangles || meshSetTriangles);
    meshDynamic = findMethod(meshClass, "MarkDynamic");
    need(filterMesh, findMethod(filterClass, "set_sharedMesh", {"UnityEngine.Mesh"}));

    need(textureCtor, findMethod(textureClass, ".ctor", {INT, INT, "UnityEngine.TextureFormat", BOOL}));
    texturePixels = findMethod(textureClass, "SetPixels32", {"UnityEngine.Color32[]"});
    if (!texturePixels) texturePixelsLevel = findMethod(textureClass, "SetPixels32", {"UnityEngine.Color32[]", INT});
    if (!texturePixels && !texturePixelsLevel) textureRaw = byteClass ? findMethod(textureClass, "LoadRawTextureData", {"System.Byte[]"}) : nullptr;
    if (!texturePixels && !texturePixelsLevel && !textureRaw) textureColors = findMethod(textureClass, "SetPixels", {"UnityEngine.Color[]"});
    ok = ok && (texturePixels || texturePixelsLevel || textureRaw || textureColors);
    textureApply = findMethod(textureClass, "Apply");
    if (!textureApply) need(textureApply2, findMethod(textureClass, "Apply", {BOOL, BOOL}));
    colorSpace = findMethod(findClass(kCore, "UnityEngine", "QualitySettings"), "get_activeColorSpace");
    return ok;
}

}

bool init() {
    using il2cpp::findClass, il2cpp::findField, il2cpp::findMethod;
    constexpr auto V3 = "UnityEngine.Vector3", Q = "UnityEngine.Quaternion", COL = "UnityEngine.Color",
                   OBJ = "UnityEngine.Object", STR = "System.String", TYPE = "System.Type",
                   INT = "System.Int32", FLT = "System.Single", BOOL = "System.Boolean";

    goClass = findClass(kCore, "UnityEngine", "GameObject");
    auto* object = findClass(kCore, "UnityEngine", "Object");
    auto* component = findClass(kCore, "UnityEngine", "Component");
    auto* transform = findClass(kCore, "UnityEngine", "Transform");
    auto* rect = findClass(kCore, "UnityEngine", "RectTransform");
    auto* material = findClass(kCore, "UnityEngine", "Material");
    auto* shader = findClass(kCore, "UnityEngine", "Shader");
    auto* layerMask = findClass(kCore, "UnityEngine", "LayerMask");
    auto* cam = findClass(kCore, "UnityEngine", "Camera");
    auto* time = findClass(kCore, "UnityEngine", "Time");
    auto* quality = findClass(kCore, "UnityEngine", "QualitySettings");
    auto* physics = findClass("UnityEngine.PhysicsModule", "UnityEngine", "Physics");
    auto* clip = findClass("UnityEngine.AudioModule", "UnityEngine", "AudioClip");
    auto* listener = findClass("UnityEngine.AudioModule", "UnityEngine", "AudioListener");
    audioSourceClass = findClass("UnityEngine.AudioModule", "UnityEngine", "AudioSource");
    rigidbodyClass = findClass("UnityEngine.PhysicsModule", "UnityEngine", "Rigidbody");
    rendererClass = findClass(kCore, "UnityEngine", "Renderer");
    colliderClass = findClass("UnityEngine.PhysicsModule", "UnityEngine", "Collider");
    tmpClass = findClass("Unity.TextMeshPro", "TMPro", "TextMeshPro");
    auto* net = findClass(kGame, "", "NetworkSystem");
    auto* tagger = findClass(kGame, "", "GorillaTagger");
    auto* poller = findClass(kGame, "", "ControllerInputPoller");
    auto* playerClass = findClass(kGame, "GorillaLocomotion", "GTPlayer");
    auto* sky = findClass(kGame, "", "BetterDayNightManager");
    auto* light = findClass(kGame, "", "GameLightingManager");
    auto* fog = findClass(kGame, "GorillaTag.Rendering", "ZoneShaderSettings");

    bool ok = rendererClass && colliderClass;
    auto need = [&ok](auto& slot, auto* found) { slot = found; ok = ok && found; };

    need(goCreatePrimitive, findMethod(goClass, "CreatePrimitive", {"UnityEngine.PrimitiveType"}));
    need(goGetTransform, findMethod(goClass, "get_transform"));
    need(goGetComponent, findMethod(goClass, "GetComponent", {TYPE}));
    need(goSetLayer, findMethod(goClass, "set_layer", {INT}));
    need(objDestroy, findMethod(object, "Destroy", {OBJ}));
    need(componentGetTransform, findMethod(component, "get_transform"));
    need(trGetPos, findMethod(transform, "get_position"));
    need(trGetRot, findMethod(transform, "get_rotation"));
    need(trSetPos, findMethod(transform, "set_position", {V3}));
    need(trSetRot, findMethod(transform, "set_rotation", {Q}));
    need(trSetScale, findMethod(transform, "set_localScale", {V3}));
    need(rendererGetMaterial, findMethod(rendererClass, "get_material"));
    need(materialSetColor, findMethod(material, "set_color", {COL}));
    need(cachedPtr, findField(object, "m_CachedPtr"));

    need(netInstance, findField(net, "Instance"));
    need(netInRoom, findMethod(net, "get_InRoom"));
    need(netIsPrivate, findMethod(net, "get_SessionIsPrivate"));
    need(netGameMode, findMethod(net, "get_GameModeString"));
    netRoomName = findMethod(net, "get_RoomName");
    need(taggerInstance, findField(tagger, "_instance"));
    need(leftHandField, findField(tagger, "leftHandTransform"));
    need(rightHandField, findField(tagger, "rightHandTransform"));
    need(headField, findField(tagger, "headCollider"));
    need(pollerInstance, findField(poller, "instance"));
    need(leftGrabField, findField(poller, "leftGrab"));
    need(rightGrabField, findField(poller, "rightGrab"));
    need(xField, findField(poller, "leftControllerPrimaryButton"));
    need(yField, findField(poller, "leftControllerSecondaryButton"));
    need(aField, findField(poller, "rightControllerPrimaryButton"));
    need(bField, findField(poller, "rightControllerSecondaryButton"));
    need(playerUpdate, findMethod(playerClass, "LateUpdate"));

    leftTriggerField = findField(poller, "leftControllerIndexFloat");
    rightTriggerField = findField(poller, "rightControllerIndexFloat");
    leftStickField = findField(poller, "leftControllerPrimary2DAxis");
    rightStickField = findField(poller, "rightControllerPrimary2DAxis");

    shaderFind = findMethod(shader, "Find", {STR});
    materialSetShader = findMethod(material, "set_shader", {"UnityEngine.Shader"});
    goCtor = findMethod(goClass, ".ctor");
    goAddComponent = findMethod(goClass, "AddComponent", {TYPE});
    goSetActive = findMethod(goClass, "SetActive", {BOOL});
    dontDestroy = findMethod(object, "DontDestroyOnLoad", {OBJ});
    layerFromName = findMethod(layerMask, "NameToLayer", {STR});

    tmpSetText = findMethod(tmpClass, "set_text", {STR});
    tmpSetAlignment = findMethod(tmpClass, "set_alignment", {"TMPro.TextAlignmentOptions"});
    tmpSetColor = findMethod(tmpClass, "set_color", {COL});
    tmpSetAutoSize = findMethod(tmpClass, "set_enableAutoSizing", {BOOL});
    tmpSetMinSize = findMethod(tmpClass, "set_fontSizeMin", {FLT});
    tmpSetFontSize = findMethod(tmpClass, "set_fontSize", {FLT});
    rectSetSize = findMethod(rect, "set_sizeDelta", {"UnityEngine.Vector2"});

    playerInstance = findMethod(playerClass, "get_Instance");
    playerTeleport = findMethod(playerClass, "TeleportTo", {V3, Q, BOOL, BOOL});
    playerBody = findMethod(playerClass, "get_playerRigidBody");
    playerTurn = findMethod(playerClass, "Turn", {FLT});
    playerTouching = findMethod(playerClass, "IsHandTouching", {BOOL});
    playerController = findMethod(playerClass, "GetControllerTransform", {BOOL});
    playerScale = findMethod(playerClass, "get_NativeScale");
    tuneField = {findField(playerClass, "maxJumpSpeed"), findField(playerClass, "_jumpMultiplier"),
                 findField(playerClass, "slideControl"), findField(playerClass, "defaultSlideFactor"),
                 findField(playerClass, "iceThreshold")};
    playerSlip = findMethod(playerClass, "SetMaximumSlipThisFrame");
    realTimeField = findField(playerClass, "debugMovement");
    bodySetCollisions = findMethod(rigidbodyClass, "set_detectCollisions", {BOOL});
    frozenField = findField(playerClass, "disableMovement");
    layersField = findField(playerClass, "locomotionEnabledLayers");
    bodyGetVel = findMethod(rigidbodyClass, "get_linearVelocity");
    bodySetVel = findMethod(rigidbodyClass, "set_linearVelocity", {V3});
    physicsRaycast = findMethod(physics, "Raycast", {V3, V3, "UnityEngine.RaycastHit&", FLT, INT});
    tagVibrate = findMethod(tagger, "StartVibration", {BOOL, FLT, FLT});
    netLeave = findMethod(net, "ReturnToSinglePlayer");

    rigClass = findClass(kGame, "", "VRRig");
    auto* map = findClass(kGame, "", "VRMap");
    rigPost = findMethod(rigClass, "PostTick");
    localRig = findField(rigClass, "gLocalRig");
    rigCreator = findField(rigClass, "creator");
    if (auto* person = findClass(kGame, "", "NetPlayer")) playerActor = findMethod(person, "get_ActorNumber");
    rigTeleportField = findField(rigClass, "justTeleportedSendsRemaining");
    handSound = findMethod(rigClass, "PlayHandTapLocal", {INT, BOOL, FLT});
    auto* mic = findClass("PhotonVoice", "Photon.Voice.Unity", "Recorder");
    netRecorder = findMethod(net, "get_LocalRecorder");
    micGetOn = findMethod(mic, "get_IsRecording");
    micSetOn = findMethod(mic, "set_IsRecording", {BOOL});
    micRestart = findMethod(mic, "RestartRecording", {BOOL});
    micSetEcho = findMethod(mic, "set_DebugEchoMode", {BOOL});
    micGetRate = findMethod(mic, "get_SamplingRate");
    micSetRate = findMethod(mic, "set_SamplingRate", {"POpusCodec.Enums.SamplingRate"});
    micGetBits = findMethod(mic, "get_Bitrate");
    micSetBits = findMethod(mic, "set_Bitrate", {INT});
    micSetSource = findMethod(mic, "set_SourceType", {"Photon.Voice.Unity.Recorder.InputSourceType"});
    if (!micSetSource) micSetSource = il2cpp::findAnyMethod(mic, "set_SourceType", 1);
    micSetClip = findMethod(mic, "set_AudioClip", {"UnityEngine.AudioClip"});
    micSetLoop = findMethod(mic, "set_LoopAudioClip", {BOOL});
    webRequestClass = findClass("UnityEngine.UnityWebRequestModule", "UnityEngine.Networking", "UnityWebRequest");
    if (!webRequestClass) webRequestClass = il2cpp::findClassAnywhere("UnityEngine.UnityWebRequestModule", "UnityEngine.Networking", "UnityWebRequest");
    downloadHandlerClass = findClass("UnityEngine.UnityWebRequestModule", "UnityEngine.Networking", "DownloadHandler");
    multimediaClass = findClass("UnityEngine.UnityWebRequestModule", "UnityEngine.Networking", "UnityWebRequestMultimedia");
    downloadAudioClass = findClass("UnityEngine.UnityWebRequestModule", "UnityEngine.Networking", "DownloadHandlerAudioClip");
    webGet = findMethod(webRequestClass, "Get", {STR});
    webSend = findMethod(webRequestClass, "SendWebRequest");
    webIsDone = findMethod(webRequestClass, "get_isDone");
    webGetError = findMethod(webRequestClass, "get_error");
    webGetHandler = findMethod(webRequestClass, "get_downloadHandler");
    webDispose = findMethod(webRequestClass, "Dispose");
    dhText = findMethod(downloadHandlerClass, "get_text");
    audioGetClip = findMethod(multimediaClass, "GetAudioClip", {STR, "UnityEngine.AudioType"});
    if (!audioGetClip) audioGetClip = il2cpp::findAnyMethod(multimediaClass, "GetAudioClip", 2);
    audioGetContent = findMethod(downloadAudioClass, "GetContent", {"UnityEngine.Networking.UnityWebRequest"});
    if (!audioGetContent) audioGetContent = il2cpp::findAnyMethod(downloadAudioClass, "GetContent", 1);
    clipLength = findMethod(clip, "get_length");
    rigParts = {findField(rigClass, "head"), findField(rigClass, "leftHand"), findField(rigClass, "rightHand")};
    mapTarget = findField(map, "rigTarget");
    mapTwist = findField(map, "trackingRotationOffset");
    mapShift = findField(map, "trackingPositionOffset");
    auto* bender = findClass(kGame, "", "GorillaIK");
    auto* benders = findClass(kGame, "", "GorillaIKMgr");
    bendUpdate = findMethod(benders, "LateUpdate");
    bendPlayer = findField(benders, "playerIK");
    bendTrack = findMethod(bender, "SkeletonUpdate");
    bendCan = findField(bender, "canUseUpdatedIK");
    bendUsing = findField(bender, "usingUpdatedIK");
    bendBody = findField(bender, "targetBodyRot");
    bendStart = findField(bender, "bodyInitialRot");
    bendLeft = findField(bender, "leftElbowDirection");
    bendRight = findField(bender, "rightElbowDirection");
    bendShoulders = findField(bender, "projectedBodyRotation");
    trSetLocalRot = findMethod(transform, "set_localRotation", {Q});

    timeSetScale = findMethod(time, "set_timeScale", {FLT});
    skyInstance = findField(sky, "instance");
    skySet = findMethod(sky, "SetTimeOfDay", {INT, BOOL});
    skyStep = findMethod(sky, "IncrementTimeOfDay", {INT});
    skyClear = findMethod(sky, "ClearTimeOfDay", {BOOL});
    skyWeather = findMethod(sky, "SetFixedWeather", {"BetterDayNightManager.WeatherType", BOOL});
    skyClearWeather = findMethod(sky, "ClearFixedWeather", {BOOL});
    fogActive = findMethod(fog, "get_activeInstance");
    fogDefaults = findMethod(fog, "get_defaultsInstance");
    fogSet = findMethod(fog, "SetGroundFogValue", {COL, FLT, FLT, FLT});
    fogCopy = findMethod(fog, "CopySettings", {"GorillaTag.Rendering.ZoneShaderSettings", BOOL});
    lightInstance = findField(light, "instance");
    lightField = findField(light, "customVertexLightingEnabled");
    lightSet = findMethod(light, "SetCustomDynamicLightingEnabled", {BOOL});
    cameraMain = findMethod(cam, "get_main");
    cameraGetFar = findMethod(cam, "get_farClipPlane");
    cameraSetFar = findMethod(cam, "set_farClipPlane", {FLT});
    qualityGet = {findMethod(quality, "get_lodBias"), findMethod(quality, "get_globalTextureMipmapLimit"),
                  findMethod(quality, "get_antiAliasing")};
    qualitySet = {findMethod(quality, "set_lodBias", {FLT}),
                  findMethod(quality, "set_globalTextureMipmapLimit", {INT}),
                  findMethod(quality, "set_antiAliasing", {INT})};
#ifndef HV_STEAM
    auto* ovr = findClass("Oculus.VR", "", "OVRPlugin");
    rateGet = findMethod(ovr, "get_systemDisplayFrequency");
    rateSet = findMethod(ovr, "set_systemDisplayFrequency", {FLT});
    rateList = findMethod(ovr, "get_systemDisplayFrequenciesAvailable");
#endif
    listenerVolume = findMethod(listener, "set_volume", {FLT});
    clipCreate = findMethod(clip, "Create", {STR, INT, INT, INT, BOOL});
    clipSetData = findMethod(clip, "SetData", {"System.Single[]", INT});
    sourcePlay = findMethod(audioSourceClass, "PlayOneShot", {"UnityEngine.AudioClip", FLT});
    panelReady = findPanel();

    auto* behaviour = findClass(kCore, "UnityEngine", "Behaviour");
    trSetParent = findMethod(transform, "SetParent", {"UnityEngine.Transform", BOOL});
    trSetLocalPos = findMethod(transform, "set_localPosition", {V3});
    trGetLossyScale = findMethod(transform, "get_lossyScale");
    trFind = findMethod(transform, "Find", {STR});
    trGetParent = findMethod(transform, "get_parent");
    trChildCount = findMethod(transform, "get_childCount");
    trGetChild = findMethod(transform, "GetChild", {INT});
    goFind = findMethod(goClass, "Find", {STR});
    goGetActive = findMethod(goClass, "get_activeSelf");
    objName = findMethod(object, "get_name");
    componentGetObject = findMethod(component, "get_gameObject");
    behaviourSetEnabled = findMethod(behaviour, "set_enabled", {BOOL});
    rendererSetEnabled = findMethod(rendererClass, "set_enabled", {BOOL});
    rendererGetShared = findMethod(rendererClass, "get_sharedMaterial");
    sourceSetVolume = findMethod(audioSourceClass, "set_volume", {FLT});
    findAll3 = findMethod(object, "FindObjectsByType", {TYPE, "UnityEngine.FindObjectsInactive", "UnityEngine.FindObjectsSortMode"});
    if (!findAll3) findAll2 = findMethod(object, "FindObjectsByType", {TYPE, "UnityEngine.FindObjectsSortMode"});
    if (!findAll3 && !findAll2) findAll1 = findMethod(object, "FindObjectsOfType", {TYPE});
    bendClass = bender;
    boneFields = {findField(bender, "bodyBone"), findField(bender, "leftUpperArm"), findField(bender, "leftLowerArm"), findField(bender, "leftHand"),
                  findField(bender, "rightUpperArm"), findField(bender, "rightLowerArm"), findField(bender, "rightHand")};
    rigColor = findField(rigClass, "playerColor");
    if (getCosmetics = findMethod(rigClass, "get_cosmetics"); !getCosmetics) cosmeticsField = findField(rigClass, "cosmetics");
    auto* photon = findClass("PhotonUnityNetworking", "Photon.Pun", "PhotonNetwork");
    photonName = findMethod(photon, "get_NickName");
    photonPing = findMethod(photon, "GetPing");
    shotClass = findClass(kGame, "", "SlingshotProjectile");
    catchClass = findClass(kGame, "", "CatchableProjectile");
    if (auto* pools = findClass(kGame, "", "ObjectPools")) {
        poolsInstance = findField(pools, "instance");
        poolThere = findMethod(pools, "DoesPoolExist", {"UnityEngine.GameObject"});
        poolPut = findMethod(pools, "Destroy", {"UnityEngine.GameObject"});
        poolTake = findMethod(pools, "Instantiate", {"UnityEngine.GameObject", V3, Q, BOOL});
    }
    isHost = findMethod(photon, "get_IsMasterClient");
    sendTag = findMethod(findClass(kGame, "GorillaGameModes", "GameMode"), "ReportTag", {"NetPlayer"});
    tagGame = findMethod(findClass(kGame, "", "GorillaGameManager"), "get_instance");
    netMe = findMethod(findClass(kGame, "", "NetworkSystem"), "get_LocalPlayer");
    tagClass = findClass(kGame, "", "GorillaTagManager");
    rankedClass = findClass(kGame, "", "GorillaTagCompetitiveManager");
    tagHas = findMethod(tagClass, "IsInfected", {"NetPlayer"});
    tagInfect = findMethod(tagClass, "AddInfectedPlayer", {"NetPlayer", BOOL});
    tagIt = findMethod(tagClass, "ChangeCurrentIt", {"NetPlayer", BOOL});
    tagField = findField(tagClass, "isCurrentlyTag");
    tagItField = findField(tagClass, "currentIt");
    tagList = findField(tagClass, "currentInfected");
    tagWaiting = findField(tagClass, "waitingToStartNextInfectionGame");
    tagFrom = findField(tagClass, "infectedModeThreshold");
    tagWait = findField(tagClass, "tagCoolDown");
    throwClass = findClass(kGame, "", "SnowballThrowable");
    growingClass = findClass(kGame, "", "GrowingSnowballThrowable");
    throwPrefab = findField(throwClass, "projectilePrefab");
    throwIndex = findField(throwClass, "throwableMakerIndex");
    dockField = findField(rigClass, "myBodyDockPositions");
    rightThrows = findField(findClass(kGame, "", "BodyDockPositions"), "rightHandThrowables");
    getHeld = findMethod(rigClass, "get_RightThrowableProjectileIndex");
    setHeld = findMethod(rigClass, "set_RightThrowableProjectileIndex", {INT});
    itemAllowed = findMethod(rigClass, "IsItemAllowed", {"System.String"});
    itemOfThrow = il2cpp::findAnyMethod(findClass(kGame, "", "CosmeticsV2Spawner_Dirty"), "GetPlayfabIdFromThrowableIndex", 3);
    itemOfGround = il2cpp::findAnyMethod(findClass(kGame, "", "CosmeticsV2Spawner_Dirty"), "GetThrowableIDFromMaterialIndex", 3);
    loadItem = findMethod(findClass(kGame, "GorillaNetworking", "CosmeticItemRegistry"), "Cosmetic", {"System.String"});
    itemsField = findField(rigClass, "cosmeticsObjectRegistry");
    trackShot = il2cpp::findAnyMethod(findClass(kGame, "", "ProjectileTracker"), "AddAndIncrementLocalProjectile", 4);
    sendShot = il2cpp::findAnyMethod(findClass(kGame, "", "RoomSystem"), "SendLaunchProjectile", 9);
    shotKnock = findField(shotClass, "aoeKnockbackConfig");
    goGetTag = findMethod(goClass, "get_tag");
    shotLaunch = findMethod(shotClass, "Launch", {V3, V3, "NetPlayer", BOOL, BOOL, INT, FLT, BOOL, COL});
    using il2cpp::findClassAnywhere, il2cpp::findAnyMethod;
    if (!photon) photon = findClassAnywhere("PhotonUnityNetworking", "Photon.Pun", "PhotonNetwork");
    auto* someone = findClassAnywhere("PhotonRealtime", "Photon.Realtime", "Player");
    if (!rigCreator && !(rigPerson = findMethod(rigClass, "get_Creator"))) rigPerson = findMethod(rigClass, "get_OwningNetPlayer");
    punPlayer = findClassAnywhere(kGame, "", "PunNetPlayer");
    netRef = findMethod(punPlayer, "get_PlayerRef");
    photonActor = findMethod(someone, "get_ActorNumber");
    findTable(findClassAnywhere("Photon3Unity3D", "ExitGames.Client.Photon", "Hashtable"));
    photonMe = findMethod(photon, "get_LocalPlayer");
    photonOthers = findMethod(photon, "get_PlayerListOthers");
    photonRoom = findMethod(photon, "get_CurrentRoom");
    roomPlayer = findMethod(findClassAnywhere("PhotonRealtime", "Photon.Realtime", "Room"), "GetPlayer", {INT, BOOL});
    playerClass = someone;
    setMyNotes = findAnyMethod(photon, "SetPlayerCustomProperties", 1);
    findNotes(someone);
    physicsGravity = findMethod(physics, "get_gravity");
    timeGetScale = findMethod(time, "get_timeScale");
    windClass = findClass(kGame, "", "ForceVolume");
    rigCamera = findField(rigClass, "mainCamera");
    rigBodyRenderer = findField(rigClass, "bodyRenderer");
    rigActiveBody = findMethod(findClass(kGame, "", "GorillaBodyRenderer"), "get_ActiveBody");
    voiceClass = findClass(kGame, "", "GorillaSpeakerLoudness");
    voiceField = findField(voiceClass, "loudness");
    ambienceClass = findClass(kGame, "", "TimeOfDayDependentAudio");
    ambienceSources = findField(ambienceClass, "audioSources");
    if (!panelReady) LOGI("the ImGui Menu isn't available in this version of the game");
    return ok;
}

MethodInfo const* updateMethod() { return playerUpdate; }

static bool posesKnown() { return localRig && rigParts[0] && rigParts[1] && rigParts[2] && mapTarget; }
static void learnNotes();
static bool notesKnown() { return (playerNotes || playerNotesField) && (playerSetNotes || setMyNotes) && tableClass && tableCtor && tableGet && tableSet; }
char const* othersMissing() {
    if (!notesKnown()) learnNotes();
    if (!localRig) return "VRRig";
    if (!posesKnown()) return "rigTarget";
    if (!has(Need::Rig) && !findAll1 && !findAll2 && !findAll3) return "PostTick";
    if (!rigCreator && !rigPerson) return "creator";
    if (!playerActor && !(netRef && photonActor)) return "ActorNumber";
    if (!netRef && !(photonRoom && roomPlayer)) return "GetPlayer";
    if (!photonMe && !netRef) return "LocalPlayer";
    if (!playerNotes && !playerNotesField) return "CustomProperties";
    if (!playerSetNotes && !setMyNotes) return "SetCustomProperties";
    if (!tableClass || !tableCtor) return "Hashtable";
    if (!tableGet) return "get_Item";
    if (!tableSet) return "set_Item";
    return nullptr;
}
bool has(Need n) {
    auto quality = [](Quality q) { auto i = static_cast<size_t>(q); return qualityGet[i] && qualitySet[i]; };
    switch (n) {
        case Need::None: return true;
        case Need::Move: return playerInstance && playerBody && bodyGetVel && bodySetVel;
        case Need::Noclip: return has(Need::Move) && bodySetCollisions && layersField;
        case Need::Turn: return playerInstance && playerTurn;
        case Need::Raycast: return has(Need::Move) && physicsRaycast && layersField;
        case Need::Touch: return has(Need::Move) && playerTouching;
        case Need::Jump: return playerInstance && tuneField[0] && tuneField[1];
        case Need::Slide: return playerInstance && tuneField[2] && tuneField[3] && tuneField[4] && playerSlip;
        case Need::Tagging: return isHost && sendTag && tagGame && netInstance && netMe && tagHas && tagInfect && tagIt && tagField && tagItField && tagList && tagWaiting && tagFrom && tagWait;
        case Need::Freeze: return playerInstance && frozenField;
        case Need::Arms: return playerInstance;
        case Need::Hands: return playerInstance && playerController;
        case Need::TimeScale: return timeSetScale;
        case Need::Sky: return skyInstance && skySet && skyStep && skyClear;
        case Need::Weather: return skyInstance && skyWeather && skyClearWeather;
        case Need::Fog: return fogActive && fogSet && fogDefaults && fogCopy;
        case Need::Light: return lightInstance && lightField && lightSet;
        case Need::View: return cameraMain && cameraGetFar && cameraSetFar;
        case Need::Lod: return quality(Quality::Lod);
        case Need::Textures: return quality(Quality::TextureLimit);
        case Need::Smoothing: return quality(Quality::AntiAliasing);
        case Need::Volume: return listenerVolume;
        case Need::Physics: return goAddComponent && rigidbodyClass && bodySetVel;
        case Need::Leave: return netLeave;
        case Need::Sounds: return localRig && handSound;
        case Need::Panel: return panelReady;
        case Need::Models: return panelReady && trSetParent && trSetLocalPos && trSetLocalRot;
        case Need::Body: return has(Need::Models) && localRig && componentGetObject && bendClass && std::all_of(boneFields.begin(), boneFields.end(), [](F f) { return f; });
        case Need::Voice: return localRig && componentGetObject && voiceClass && voiceField;
        case Need::Hide: return has(Need::Rig) && rigBodyRenderer && rigActiveBody && rendererSetEnabled;
        case Need::Snow: return goFind && trFind && goSetActive && goGetActive && componentGetObject;
        case Need::Leaves: return goFind && trChildCount && trGetChild && objName && componentGetObject && goSetActive && goGetActive;
        case Need::SkyColor: return goFind && shaderFind && materialClass && materialCtor && rendererGetShared && rendererSetMaterial;
        case Need::Ambience: return (findAll1 || findAll2 || findAll3) && ambienceClass && ambienceSources && behaviourSetEnabled && sourceSetVolume;
        case Need::Cosmetics: return localRig && (getCosmetics || cosmeticsField) && rigCamera && trFind && trGetParent && goSetActive && goGetActive;
        case Need::MapZones: return goFind && trChildCount && trGetChild && trGetLossyScale && componentGetObject && goGetActive;
        case Need::Wind: return (findAll1 || findAll2 || findAll3) && windClass && trGetLossyScale;
        case Need::Nickname: return photonName;
        case Need::Gravity: return physicsGravity;
        case Need::Clock: return timeGetScale;
        case Need::Ping: return photonPing;
        case Need::Projectiles: return shotClass && shotKnock && poolsInstance && poolThere && poolTake && poolPut && goGetTag && objName && shotLaunch && componentGetObject && goGetActive && behaviourSetEnabled;
        case Need::Others: return !othersMissing();
        case Need::Mic: return netRecorder && micGetOn && micSetOn && micRestart && micSetEcho && micGetRate && micSetRate && micGetBits && micSetBits;
        case Need::Soundboard: return netRecorder && micSetOn && micRestart && micSetSource && micSetClip && micSetLoop && webGet && webSend && webIsDone && webGetError && webGetHandler && dhText && audioGetClip && audioGetContent && clipLength;
        case Need::Rig: return rigHook != kFailed && rigPost && localRig && rigParts[0] && rigParts[1] && rigParts[2] && mapTarget && mapTwist;
    }
    return false;
}

LobbyInfo lobbyInfo() {
    LobbyInfo info;
    auto* net = singleton(netInstance);
    if (!net) return info;
    info.inRoom = il2cpp::unbox<bool>(invoke(netInRoom, net, nullptr, true));
    if (!info.inRoom.value_or(false)) return info;
    info.isPrivate = il2cpp::unbox<bool>(invoke(netIsPrivate, net, nullptr, true));
    auto mode = invoke(netGameMode, net, nullptr, true);
    if (mode.ok && mode.value) info.gameMode = il2cpp::toString(mode.value);
    return info;
}

std::string roomName() {
    auto* net = singleton(netInstance);
    if (!net || !netRoomName) return {};
    auto name = invoke(netRoomName, net, nullptr, true);
    return name.ok && name.value ? il2cpp::toString(name.value) : std::string();
}

void leaveLobby() {
    if (auto* net = singleton(netInstance)) invoke(netLeave, net, nullptr, true);
}

std::optional<Input> input() {
    auto* p = singleton(pollerInstance);
    if (!p) return std::nullopt;
    Input in{field<bool>(p, leftGrabField), field<bool>(p, rightGrabField),
                 field<bool>(p, xField), field<bool>(p, yField),
                 field<bool>(p, aField), field<bool>(p, bField),
                 field<float>(p, leftTriggerField), field<float>(p, rightTriggerField),
                 field<Vec2>(p, leftStickField), field<Vec2>(p, rightStickField)};
#ifdef HV_STEAM
    steam::addKeys(in);
#endif
    return in;
}

std::optional<Pose> hand(bool left) {
    return poseOf(field<Il2CppObject*>(singleton(taggerInstance), left ? leftHandField : rightHandField));
}

std::optional<Pose> head() {
    auto* collider = field<Il2CppObject*>(singleton(taggerInstance), headField);
    return isAlive(collider) ? poseOf(call(componentGetTransform, collider)) : std::nullopt;
}

Vec3 velocity() {
    auto* b = body();
    return b ? get<Vec3>(bodyGetVel, b).value_or(Vec3{}) : Vec3{};
}
void setVelocity(Vec3 v) {
    if (auto* b = body()) call(bodySetVel, b, v);
}
Vec3 position() {
    auto* p = player();
    auto pose = p ? poseOf(call(componentGetTransform, p)) : std::nullopt;
    return pose ? pose->pos : Vec3{};
}
void setPosition(Vec3 v) {
    auto* p = player();
    if (!p) return;
    auto* transform = call(componentGetTransform, p);
    auto now = poseOf(transform);
    if (now && playerTeleport && length(v - now->pos) > 2) call(playerTeleport, p, v, now->rot, false, false);
    else call(trSetPos, transform, v);
}
void turn(float degrees) {
    if (auto* p = player()) call(playerTurn, p, degrees);
}
bool touching(bool leftHand) {
    auto* p = player();
    return p && get<bool>(playerTouching, p, leftHand).value_or(false);
}
float tune(Tune t) { return field<float>(player(), tuneField[static_cast<size_t>(t)]); }
void setTune(Tune t, float value) {
    if (auto* p = player()) il2cpp::writeField(p, tuneField[static_cast<size_t>(t)], &value);
}
void slipThisFrame() {
    if (auto* p = player()) call(playerSlip, p);
}
void setCollisions(bool on) {
    static bool changed = false;
    static int layers = 0;
    auto* p = player();
    auto* b = body();
    if (!p || !b || on != changed) return;
    changed = !on;
    if (!on) layers = field<int>(p, layersField);
    int use = on ? layers : 0;
    il2cpp::writeField(p, layersField, &use);
    call(bodySetCollisions, b, on);
}
void setFrozen(bool on) {
    if (auto* p = player()) il2cpp::writeField(p, frozenField, &on);
}
static Il2CppObject* tagRound() {
    auto* g = has(Need::Tagging) ? call(tagGame, nullptr) : nullptr;
    if (!isAlive(g)) return nullptr;
    static Il2CppClass* seen = nullptr;
    static bool good = false;
    if (auto* c = il2cpp::classOf(g); c != seen) seen = c, good = c != rankedClass && il2cpp::findField(c, "isCurrentlyTag") == tagField;
    return good ? g : nullptr;
}
static Il2CppObject* netPlayer() {
    auto* net = singleton(netInstance);
    return net ? invoke(netMe, net, nullptr, true).value : nullptr;
}
static bool hosting() {
    return lobbyInfo().inRoom.value_or(false) && get<bool>(isHost, nullptr).value_or(false);
}
std::optional<bool> amTagged() {
    auto *g = lobbyInfo().inRoom.value_or(false) ? tagRound() : nullptr, *me = g ? netPlayer() : nullptr;
    return me ? get<bool>(tagHas, g, me) : std::nullopt;
}
TagState tagState() {
    if (!hosting()) return TagState::NotHost;
    auto *g = tagRound(), *me = netPlayer();
    if (!g || !me) return TagState::NoTagGame;
    return get<bool>(tagHas, g, me).value_or(false) ? TagState::Tagged : TagState::Free;
}
static bool setTagged(Il2CppObject* g, Il2CppObject* person, bool on) {
    if (get<bool>(tagHas, g, person).value_or(on) == on) return false;
    bool withStop = true;
    if (field<bool>(g, tagField)) {
        if (!on) return il2cpp::writeField(g, tagItField, nullptr), true;
        void* args[]{person, &withStop};
        return invoke(tagIt, g, args, true).ok;
    }
    if (field<bool>(g, tagWaiting)) return false;
    if (on) {
        void* args[]{person, &withStop};
        return invoke(tagInfect, g, args, true).ok;
    }
    auto* list = field<Il2CppObject*>(g, tagList);
    static Il2CppClass* listClass = nullptr;
    static M remove = nullptr;
    if (list && il2cpp::classOf(list) != listClass) listClass = il2cpp::classOf(list), remove = il2cpp::findAnyMethod(listClass, "Remove", 1);
    return list && remove && get<bool>(remove, list, person).value_or(false);
}
bool tagMe(bool on) {
    auto now = tagState();
    return (now == TagState::Free || now == TagState::Tagged) && setTagged(tagRound(), netPlayer(), on);
}
template <class T> struct Rule {
    il2cpp::Ref changed;
    T normal{};
    void set(F f, std::optional<T> to) {
        auto* was = changed.get();
        if (was && !isAlive(was)) changed.reset(), was = nullptr;
        auto* g = to && hosting() ? tagRound() : nullptr;
        if (was && was != g) il2cpp::writeField(was, f, &normal), changed.reset(), was = nullptr;
        if (!g) return;
        if (!was) normal = field<T>(g, f), changed = il2cpp::Ref(g);
        il2cpp::writeField(g, f, &*to);
    }
};
void setInfectionFrom(std::optional<int> players) {
    static Rule<int> rule;
    rule.set(tagFrom, players);
}
static Il2CppObject* agreeRound() { return canAgree(lobbyInfo()) ? tagRound() : nullptr; }
static Il2CppObject* clubRound() { return isClubLobby(lobbyInfo(), roomName()) ? tagRound() : nullptr; }
void stopTagging(bool on) {
    static Rule<float> rule;
    rule.set(tagWait, on && hosting() && clubRound() ? std::optional(1e9f) : std::nullopt);
}
bool onlyOneIt() {
    auto* g = tagRound();
    return g && field<bool>(g, tagField);
}
void setArmLength(float multiplier) {
    auto* p = player();
    if (!p) return;
    float s = get<float>(playerScale, p).value_or(1) * multiplier;
    call(trSetScale, call(componentGetTransform, p), Vec3{s, s, s});
}

std::optional<Vec3> controller(bool left) {
    auto* p = player();
    auto pose = p ? poseOf(call(playerController, p, left)) : std::nullopt;
    return pose ? std::optional(pose->pos) : std::nullopt;
}
void setController(bool left, Vec3 v) {
    auto* p = player();
    auto* transform = p ? call(playerController, p, left) : nullptr;
    if (isAlive(transform)) call(trSetPos, transform, v);
}

std::optional<Vec3> raycast(Vec3 from, Vec3 direction, float distance, Vec3* normal) {
    int layers = field<int>(player(), layersField, -1);
    if (layers == 0) return std::nullopt;
    alignas(8) float hit[64]{};
    void* args[]{&from, &direction, hit, &distance, &layers};
    if (!il2cpp::unbox<bool>(invoke(physicsRaycast, nullptr, args)).value_or(false)) return std::nullopt;
    if (normal) *normal = {hit[3], hit[4], hit[5]};
    return Vec3{hit[0], hit[1], hit[2]};
}

void vibrate(bool leftHand, float strength, float seconds) {
    if (auto* t = singleton(taggerInstance)) call(tagVibrate, t, leftHand, strength, seconds);
}

namespace {
struct RigParts { Il2CppObject *body, *head, *left, *right; };
std::optional<RigParts> rigTransforms(Il2CppObject* r) {
    if (!r || !posesKnown()) return std::nullopt;
    auto target = [r](size_t i) { return field<Il2CppObject*>(field<Il2CppObject*>(r, rigParts[i]), mapTarget); };
    RigParts p{call(componentGetTransform, r), target(0), target(1), target(2)};
    if (!isAlive(p.body) || !isAlive(p.head) || !isAlive(p.left) || !isAlive(p.right)) return std::nullopt;
    return p;
}
std::optional<RigParts> rigTransforms() { return rigTransforms(singleton(localRig)); }
void place(RigParts const& p, RigPose const& r) {
    for (auto [t, pose] : {std::pair{p.body, r.body}, {p.head, r.head}, {p.left, r.left}, {p.right, r.right}}) {
        call(trSetPos, t, pose.pos);
        call(trSetRot, t, pose.rot);
    }
}
struct { int actor = -1; std::optional<RigPose> pose; Il2CppObject* rig = nullptr; int seen = 0, frame = 0; } shown;
Il2CppObject* personOf(Il2CppObject* rig) { return rigCreator ? field<Il2CppObject*>(rig, rigCreator) : call(rigPerson, rig); }
Il2CppObject* photonOf(Il2CppObject* rig) {
    auto* person = netRef ? personOf(rig) : nullptr;
    return person && il2cpp::classOf(person) == punPlayer ? call(netRef, person) : nullptr;
}
int actorOf(Il2CppObject* rig) {
    auto* person = personOf(rig);
    if (person && playerActor) return il2cpp::unbox<int>(invoke(playerActor, person, nullptr, true)).value_or(-1);
    auto* known = photonOf(rig);
    return known ? get<int>(photonActor, known).value_or(-1) : -1;
}
void placeShown() {
    if (!shown.pose || !shown.rig || shown.frame - shown.seen > 2 || !isAlive(shown.rig)) return;
    if (auto p = rigTransforms(shown.rig)) place(*p, *shown.pose);
}
void showBody(Il2CppObject* monkey, bool on) {
    auto* look = field<Il2CppObject*>(monkey, rigBodyRenderer);
    auto* skin = isAlive(look) ? call(rigActiveBody, look) : nullptr;
    if (isAlive(skin)) call(rendererSetEnabled, skin, on);
}
void (*beforeRig)();
void (*afterRig)();
bool (*bendRig)();
struct Seen {
    Il2CppObject* rig;
    int frame, who = -1;
    bool hidden = false;
    il2cpp::Ref bender = {}, voice = {};
};
std::vector<Seen> seen;
bool around(Seen const& s) { return shown.frame - s.frame <= 2 && isAlive(s.rig); }
Seen* find(int who) {
    for (auto& s : seen) if (s.who == who && around(s)) return &s;
    return nullptr;
}
Il2CppObject* rigOf(int who) {
    if (who == kMe) return singleton(localRig);
    auto* s = find(who);
    return s ? s->rig : nullptr;
}
void see(Il2CppObject* rig) {
    auto at = std::find_if(seen.begin(), seen.end(), [rig](auto& s) { return s.rig == rig; });
    if (at == seen.end()) at = seen.insert(seen.end(), Seen{rig, shown.frame});
    at->frame = shown.frame;
    if (at->hidden) showBody(rig, false);
}
bool isMine(Il2CppObject* rig) { return rig && rig == il2cpp::readStaticObject(localRig); }
}
void beforePostTick(Il2CppObject* self) {
    if (rigHook == kHooked && isMine(self)) beforeRig();
}
void afterPostTick(Il2CppObject* self) {
    if (rigHook != kHooked) return;
    bool mine = isMine(self);
    if (mine) {
        afterRig();
        shown.frame++;
        placeShown();
    } else if (shown.pose && shown.actor > 0 && actorOf(self) == shown.actor) {
        shown.rig = self, shown.seen = shown.frame;
        placeShown();
    }
    if (!mine) see(self);
    if (mine && monkeyHidden) showBody(self, false);
}

namespace {
bool canBend() {
    return bendUpdate && bendPlayer && bendTrack && bendCan && bendUsing && bendBody && bendLeft && bendRight && bendShoulders && trSetLocalRot;
}
void (*afterBend)();
bool heldBack = false;
}
void beforeBending() {
    if (rigHook != kHooked || !canBend()) return;
    auto* p = singleton(bendPlayer);
    bool no = false;
    heldBack = p && field<bool>(p, bendCan) && bendRig();
    if (heldBack) il2cpp::writeField(p, bendCan, &no);
}
void afterBending() {
    if (rigHook != kHooked || !canBend()) return;
    bool yes = true;
    if (auto* p = singleton(bendPlayer); p && heldBack) il2cpp::writeField(p, bendCan, &yes);
    heldBack = false;
    if (afterBend) afterBend();
}

#ifndef HV_STEAM
namespace {
using Hooked = void (*)(Il2CppObject*, MethodInfo const*);
Hooked originalPostTick, originalBend;
void postTickHook(Il2CppObject* self, MethodInfo const* m) {
    beforePostTick(self);
    originalPostTick(self, m);
    afterPostTick(self);
}
void bendHook(Il2CppObject* self, MethodInfo const* m) {
    beforeBending();
    originalBend(self, m);
    afterBending();
}
}
#endif

std::optional<RigPose> rig() {
    auto* r = singleton(localRig);
    auto p = rigTransforms(r);
    if (!p) return std::nullopt;
    auto body = poseOf(p->body), head = poseOf(p->head), left = poseOf(p->left), right = poseOf(p->right);
    if (!body || !head || !left || !right) return std::nullopt;
    auto twist = [r](size_t i) {
        auto d = field<Vec3>(field<Il2CppObject*>(r, rigParts[i]), mapTwist);
        return euler(d.x, d.y, d.z);
    };
    return RigPose{*body, *head, *left, *right, twist(1), twist(2), {}};
}
void setRig(RigPose const& r) {
    auto p = rigTransforms();
    if (p) place(*p, r);
}
void showPlayer(int actor, std::optional<RigPose> pose) {
    if (actor != shown.actor || !pose) shown.rig = nullptr;
    shown.actor = actor, shown.pose = pose;
}
Torso torso() {
    auto* p = canBend() ? singleton(bendPlayer) : nullptr;
    if (!p || !field<bool>(p, bendUsing)) return {Torso::Straight, {}, {}, {}};
    return {Torso::Held, field<Quat>(p, bendBody), field<Vec3>(p, bendLeft), field<Vec3>(p, bendRight)};
}
Quat torsoTurn() {
    auto t = torso();
    if (t.kind != Torso::Held || !bendStart) return {};
    Quat skeleton = euler(-90, 0, 0), straight = field<Quat>(singleton(bendPlayer), bendStart), turn = skeleton * t.body * inverse(skeleton * straight);
    float n = dot(turn, turn);
    return std::fabs(n - 1) < 0.1f ? mix(turn, turn, 0) : Quat{};
}
void trackTorso() {
    if (auto* p = singleton(bendPlayer)) call(bendTrack, p);
}
void setTorso(Torso const& t) {
    auto* p = singleton(bendPlayer);
    if (!p || t.kind == Torso::Live) return;
    bool use = t.kind == Torso::Held && field<bool>(p, bendUsing);
    il2cpp::writeField(p, bendUsing, &use);
    if (!use) return;
    Torso copy = t;
    il2cpp::writeField(p, bendBody, &copy.body);
    il2cpp::writeField(p, bendLeft, &copy.leftElbow);
    il2cpp::writeField(p, bendRight, &copy.rightElbow);
    if (auto* s = field<Il2CppObject*>(p, bendShoulders); isAlive(s)) call(trSetLocalRot, s, t.body);
}
void rigTeleported() {
    int sends = 3;
    if (auto* r = singleton(localRig); r && rigTeleportField) il2cpp::writeField(r, rigTeleportField, &sends);
}
void watchRig(void (*before)(), void (*after)(), bool (*bend)()) {
    if (rigHook != kNotYet || !has(Need::Rig) || !singleton(localRig)) return;
    beforeRig = before;
    afterRig = after;
    bendRig = bend;
#ifdef HV_STEAM
    rigHook = kHooked;
    if (!canBend()) LOGE("couldn't follow body tracking, so some rig mods look wrong while it's on");
#else
    originalPostTick = reinterpret_cast<Hooked>(rigPost->methodPointer);
    rigHook = il2cpp::replaceVirtual(rigClass, rigPost, reinterpret_cast<void*>(postTickHook)) ? kHooked : kFailed;
    if (rigHook == kFailed) LOGE("couldn't follow your monkey's pose, so the Rig tab stays off");
    else LOGI("rig ready");
    if (rigHook != kHooked) return;
    if (canBend()) il2cpp::replaceMessage(bendUpdate, reinterpret_cast<void*>(bendHook), reinterpret_cast<void**>(&originalBend));
    else LOGE("couldn't follow body tracking, so some rig mods look wrong while it's on");
#endif
}

bool whenPosed(void (*posed)()) {
    afterBend = posed;
    return rigHook == kHooked && canBend();
}

void setTimeScale(float s) {
    call(timeSetScale, nullptr, s);
    bool scaled = s != 1;
    if (auto* p = player(); p && realTimeField) il2cpp::writeField(p, realTimeField, &scaled);
}
void setTimeOfDay(int index) {
    if (auto* s = singleton(skyInstance)) call(skySet, s, index, true);
}
void stepTimeOfDay(int change) {
    if (auto* s = singleton(skyInstance)) call(skyStep, s, change);
}
void resetTimeOfDay() {
    if (auto* s = singleton(skyInstance)) call(skyClear, s, true);
}
void setRain(bool on) {
    int weather = on;
    if (auto* s = singleton(skyInstance)) call(skyWeather, s, weather, true);
}
void resetWeather() {
    if (auto* s = singleton(skyInstance)) call(skyClearWeather, s, true);
}
void setFog(Color c, float fade, float height, float heightFade) {
    auto* f = call(fogActive, nullptr);
    if (isAlive(f)) call(fogSet, f, c, fade, height, heightFade);
}
void resetFog() {
    auto *f = call(fogActive, nullptr), *defaults = call(fogDefaults, nullptr);
    if (isAlive(f) && isAlive(defaults)) call(fogCopy, f, defaults, false);
}
void setFullbright(bool on) {
    static bool wasLit = false;
    auto* l = singleton(lightInstance);
    if (!l) return;
    bool lit = field<bool>(l, lightField);
    if (on ? lit : wasLit) call(lightSet, l, !on);
    wasLit = on && (wasLit || lit);
}
float viewDistance() {
    auto* c = camera();
    return c ? get<float>(cameraGetFar, c).value_or(500) : 500;
}
void setViewDistance(float d) {
    if (auto* c = camera()) call(cameraSetFar, c, d);
}
float quality(Quality q) {
    auto* m = qualityGet[static_cast<size_t>(q)];
    if (q == Quality::Lod) return get<float>(m, nullptr).value_or(1);
    return static_cast<float>(get<int>(m, nullptr).value_or(0));
}
void setQuality(Quality q, float value) {
    auto* m = qualitySet[static_cast<size_t>(q)];
    if (q == Quality::Lod) call(m, nullptr, value);
    else call(m, nullptr, static_cast<int>(value));
}
float displayRate() { return get<float>(rateGet, nullptr).value_or(0); }
std::vector<float> displayRates() { return il2cpp::readFloatArray(call(rateList, nullptr)); }
void setDisplayRate(float hz) { call(rateSet, nullptr, hz); }
void setVolume(float v) { call(listenerVolume, nullptr, v); }

void playClick(int sound, float volume) {
    if (!goCtor || !goAddComponent || !clipCreate || !clipSetData || !sourcePlay) return;
    static il2cpp::Ref source;
    static std::array<il2cpp::Ref, std::size(kSounds)> clips;
    if (!isAlive(source.get())) {
        auto* go = il2cpp::newObject(goClass);
        if (!invoke(goCtor, go).ok) return;
        call(dontDestroy, nullptr, go);
        source = il2cpp::Ref(call(goAddComponent, go, il2cpp::typeObject(audioSourceClass)));
    }
    auto& clip = clips[static_cast<size_t>(sound)];
    if (!isAlive(clip.get())) {
        auto const& s = kSounds[sound];
        int count = static_cast<int>(s.samples.size());
        auto* made = call(clipCreate, nullptr, il2cpp::newString(s.name), count, 1, s.rate, false);
        auto* data = il2cpp::newFloatArray(s.samples.data(), s.samples.size());
        if (!isAlive(made) || !data) return;
        clip = il2cpp::Ref(made);
        call(clipSetData, made, data, 0);
    }
    if (auto* s = source.get(); isAlive(s)) call(sourcePlay, s, clip.get(), volume);
}

void playGameSound(int id, bool left, float volume) {
    if (auto* r = singleton(localRig)) call(handSound, r, id, left, volume);
}

namespace {
Il2CppObject* recorder() {
    auto* net = has(Need::Mic) ? singleton(netInstance) : nullptr;
    auto* r = net ? call(netRecorder, net) : nullptr;
    return isAlive(r) ? r : nullptr;
}
constexpr int kMicrophoneSource = 0, kAudioClipSource = 1;
bool voicePlaying = false;
il2cpp::Ref webRequest, fetchedClip;
Fetch fetchStatus = Fetch::Idle;
bool fetchingSound = false;
std::string fetchBody;
float fetchedSeconds = 0;
void disposeRequest() {
    if (auto* old = webRequest.get(); isAlive(old)) {
        if (webDispose) call(webDispose, old);
        else if (objDestroy) call(objDestroy, nullptr, old);
    }
    webRequest.reset();
}
int audioKind(std::string const& url) {
    auto lower = url;
    for (auto& c : lower) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".ogg") == 0) return 6;
    if (lower.size() >= 4 && lower.compare(lower.size() - 4, 4, ".wav") == 0) return 8;
    return 5;
}
void beginRequest(Il2CppObject* req, bool sound) {
    disposeRequest();
    fetchStatus = Fetch::Failed;
    fetchingSound = sound;
    fetchBody.clear();
    if (!isAlive(req)) return;
    webRequest = il2cpp::Ref(req);
    call(webSend, req);
    fetchStatus = Fetch::Busy;
}
}
std::optional<bool> micRecording() {
    auto* r = recorder();
    return r ? get<bool>(micGetOn, r) : std::nullopt;
}
void setMicRecording(bool on) { if (auto* r = recorder()) call(micSetOn, r, on); }
void restartMic() { if (auto* r = recorder()) call(micRestart, r, true); }
void setMicEcho(bool on) { if (auto* r = recorder()) call(micSetEcho, r, on); }
std::optional<MicQuality> micQuality() {
    auto* r = recorder();
    auto rate = r ? get<int>(micGetRate, r) : std::nullopt, bits = r ? get<int>(micGetBits, r) : std::nullopt;
    if (!rate || !bits) return std::nullopt;
    return MicQuality{*rate, *bits};
}
void setMicQuality(MicQuality q) {
    auto* r = recorder();
    if (!r) return;
    call(micSetRate, r, q.rate);
    call(micSetBits, r, q.bits);
}

bool voiceSoundActive() { return voicePlaying; }
void fetchText(std::string const& url) {
    fetchedClip.reset();
    fetchedSeconds = 0;
    fetchStatus = Fetch::Failed;
    if (!webGet || !webSend || !webIsDone || !webGetError) return;
    Il2CppObject* arg = il2cpp::newString(url);
    beginRequest(arg ? call(webGet, nullptr, arg) : nullptr, false);
}
void fetchAudio(std::string const& url) {
    disposeRequest();
    fetchedClip.reset();
    fetchedSeconds = 0;
    fetchBody.clear();
    fetchingSound = true;
    fetchStatus = Fetch::Failed;
    if (!audioGetClip || !webSend || !webIsDone || !webGetError || !audioGetContent) return;
    Il2CppObject* arg = il2cpp::newString(url);
    if (!arg) return;
    auto* req = call(audioGetClip, nullptr, arg, audioKind(url));
    if (!isAlive(req)) return;
    webRequest = il2cpp::Ref(req);
    call(webSend, req);
    fetchStatus = Fetch::Busy;
}
Fetch fetchState() {
    if (fetchStatus != Fetch::Busy) return fetchStatus;
    auto* req = webRequest.get();
    if (!isAlive(req)) return fetchStatus = Fetch::Failed;
    if (!get<bool>(webIsDone, req).value_or(false)) return fetchStatus;
    auto* errorText = webGetError ? call(webGetError, req) : nullptr;
    std::string error = errorText ? il2cpp::toString(errorText) : "";
    if (!error.empty()) return fetchStatus = Fetch::Failed;
    if (!fetchingSound) {
        auto* handler = webGetHandler ? call(webGetHandler, req) : nullptr;
        auto* text = handler && dhText ? call(dhText, handler) : nullptr;
        fetchBody = text ? il2cpp::toString(text) : "";
        return fetchStatus = Fetch::Done;
    }
    auto* made = audioGetContent ? call(audioGetContent, nullptr, req) : nullptr;
    if (!isAlive(made)) return fetchStatus = Fetch::Failed;
    fetchedClip = il2cpp::Ref(made);
    fetchedSeconds = get<float>(clipLength, made).value_or(0);
    return fetchStatus = Fetch::Done;
}
std::string fetchTextBody() { return fetchBody; }
bool playFetchedAudio() {
    auto* r = has(Need::Soundboard) ? recorder() : nullptr;
    auto* clip = fetchedClip.get();
    if (!r || !isAlive(clip)) return false;
    call(micSetLoop, r, false);
    call(micSetClip, r, clip);
    call(micSetSource, r, kAudioClipSource);
    call(micSetOn, r, true);
    call(micRestart, r, true);
    voicePlaying = true;
    return true;
}
float fetchedAudioLength() { return fetchedSeconds; }
void stopVoiceSound() {
    if (!voicePlaying) return;
    voicePlaying = false;
    if (auto* r = recorder()) {
        call(micSetSource, r, kMicrophoneSource);
        call(micSetOn, r, true);
        call(micRestart, r, true);
    }
}

Object Object::shape(Shape s, Vec3 size, Color color, bool solid) {
    Object o;
    auto* go = call(goCreatePrimitive, nullptr, static_cast<int>(s));
    if (!go) return o;
    o.object_ = il2cpp::Ref(go);
    o.transform_ = il2cpp::Ref(call(goGetTransform, go));
    o.setSize(size);
    if (solid) call(goSetLayer, go, platformLayer());
    else destroyObject(call(goGetComponent, go, il2cpp::typeObject(colliderClass)));

    if (auto* renderer = call(goGetComponent, go, il2cpp::typeObject(rendererClass))) {
        auto* mat = call(rendererGetMaterial, renderer);
        o.material_ = il2cpp::Ref(mat);
        auto* shader = call(shaderFind, nullptr, il2cpp::newString("Universal Render Pipeline/Unlit"));
        if (mat && isAlive(shader)) call(materialSetShader, mat, shader);
        o.setColor(color);
    }
    return o;
}

Object Object::text(Vec2 size, Color color, bool topLeft) {
    Object o;
    if (!goCtor || !goAddComponent || !tmpClass || !tmpSetText) return o;
    auto* go = il2cpp::newObject(goClass);
    if (!invoke(goCtor, go).ok) return o;
    o.object_ = il2cpp::Ref(go);
    auto* label = call(goAddComponent, go, il2cpp::typeObject(tmpClass));
    if (!label) return o;
    o.label_ = il2cpp::Ref(label);
    auto* rect = call(goGetTransform, go);
    o.transform_ = il2cpp::Ref(rect);
    call(rectSetSize, rect, size);
    call(tmpSetAlignment, label, topLeft ? kAlignTopLeft : kAlignCenter);
    call(tmpSetColor, label, color);
    if (tmpSetAutoSize && tmpSetMinSize && rectSetSize) {
        call(tmpSetFontSize, label, 1.0f);
        call(tmpSetMinSize, label, 0.0f);
        call(tmpSetAutoSize, label, true);
    } else {
        call(tmpSetFontSize, label, size.y * 6);
    }
    return o;
}

bool Object::alive() const { return isAlive(object_.get()); }

void Object::destroy() {
    destroyObject(material_.get());
    destroyObject(object_.get());
    *this = Object();
}

void Object::setPose(Pose p) {
    auto* t = transform_.get();
    if (!isAlive(t)) return;
    call(trSetPos, t, p.pos);
    call(trSetRot, t, p.rot);
}

void Object::setSize(Vec3 size) {
    if (auto* t = transform_.get(); isAlive(t)) call(trSetScale, t, size);
}

void Object::setColor(Color c) {
    if (auto* m = material_.get(); isAlive(m)) call(materialSetColor, m, c);
    if (auto* l = label_.get(); isAlive(l)) call(tmpSetColor, l, c);
}

void Object::setVisible(bool on) {
    if (auto* o = object_.get(); isAlive(o)) call(goSetActive, o, on);
}

void Object::setText(std::string const& s) {
    if (auto* l = label_.get(); isAlive(l)) call(tmpSetText, l, il2cpp::newString(s));
}

void Object::addPhysics(Vec3 velocity) {
    auto* o = object_.get();
    if (!isAlive(o)) return;
    auto* rb = call(goAddComponent, o, il2cpp::typeObject(rigidbodyClass));
    if (isAlive(rb)) call(bodySetVel, rb, velocity);
}

namespace {
Il2CppObject* makePicture(unsigned char const* pixels, int width, int height) {
    auto count = static_cast<size_t>(width) * static_cast<size_t>(height);
    il2cpp::Ref texture(il2cpp::newObject(textureClass));
    if (constexpr int kRgba32 = 4; true) call(textureCtor, texture.get(), width, height, kRgba32, false);
    if (!isAlive(texture.get())) { LOGE("couldn't make a picture"); return nullptr; }
    if (textureColors) {
        il2cpp::Ref colors(il2cpp::newArray(colorClass, count));
        auto* to = static_cast<Color*>(il2cpp::arrayData(colors.get()));
        for (size_t i = 0; i < count; i++) to[i] = {pixels[i * 4] / 255.0f, pixels[i * 4 + 1] / 255.0f, pixels[i * 4 + 2] / 255.0f, pixels[i * 4 + 3] / 255.0f};
        call(textureColors, texture.get(), colors.get());
    } else {
        il2cpp::Ref data(textureRaw ? il2cpp::newArray(byteClass, count * 4) : il2cpp::newArray(color32Class, count));
        std::memcpy(il2cpp::arrayData(data.get()), pixels, count * 4);
        if (texturePixels) call(texturePixels, texture.get(), data.get());
        else if (texturePixelsLevel) call(texturePixelsLevel, texture.get(), data.get(), 0);
        else call(textureRaw, texture.get(), data.get());
    }
    if (textureApply) call(textureApply, texture.get());
    else call(textureApply2, texture.get(), false, false);
    return texture.get();
}

template <class T>
Il2CppObject* list(il2cpp::Ref& r, C c, std::vector<T> const& from) {
    if (il2cpp::arrayLength(r.get()) != from.size()) r = il2cpp::Ref(il2cpp::newArray(c, from.size()));
    if (r.get()) fill(r.get(), from);
    return r.get();
}
void setTriangles(Il2CppObject* mesh, Il2CppObject* triangles) {
    if (meshTriangles) call(meshTriangles, mesh, triangles);
    else call(meshSetTriangles, mesh, triangles, 0);
}
void setColors(Il2CppObject* mesh, il2cpp::Ref& r, std::vector<Color> const& from) {
    static bool const linear = get<int>(colorSpace, nullptr).value_or(1) == 1;
    static std::array<float, 256> const curve = [] {
        std::array<float, 256> t{};
        for (size_t i = 0; i < 256; i++) {
            float v = static_cast<float>(i) / 255;
            t[i] = !linear ? v : v <= 0.04045f ? v / 12.92f : std::pow((v + 0.055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    auto fix = [](float v) { return curve[static_cast<size_t>(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f)]; };
    if (il2cpp::arrayLength(r.get()) != from.size()) r = il2cpp::Ref(il2cpp::newArray(meshColor ? colorClass : color32Class, from.size()));
    if (!r.get()) return;
    void* colors = il2cpp::arrayData(r.get());
    for (size_t i = 0; i < from.size(); i++) {
        Color c{fix(from[i].r), fix(from[i].g), fix(from[i].b), from[i].a};
        if (meshColor) static_cast<Color*>(colors)[i] = c;
        else {
            auto* to = static_cast<unsigned char*>(colors) + i * 4;
            to[0] = static_cast<unsigned char>(c.r * 255 + 0.5f), to[1] = static_cast<unsigned char>(c.g * 255 + 0.5f);
            to[2] = static_cast<unsigned char>(c.b * 255 + 0.5f), to[3] = static_cast<unsigned char>(c.a * 255 + 0.5f);
        }
    }
    call(meshColor ? meshColor : meshColor32, mesh, r.get());
}
}

bool Panel::create(unsigned char const* pixels, int width, int height) {
    auto* shader = findShader({"Sprites/Default", "UI/Default"});
    if (!shader) { LOGE("no shader to draw the menu with"); return false; }
    il2cpp::Ref texture(makePicture(pixels, width, height));
    if (!isAlive(texture.get())) return false;

    il2cpp::Ref material(il2cpp::newObject(materialClass));
    call(materialCtor, material.get(), shader);
    call(materialTexture, material.get(), texture.get());
    call(materialQueue, material.get(), 4000);
    mesh_ = il2cpp::Ref(il2cpp::newObject(meshClass));
    call(meshCtor, mesh_.get());
    call(meshDynamic, mesh_.get());

    object_ = il2cpp::Ref(il2cpp::newObject(goClass));
    call(goCtor, object_.get());
    if (!isAlive(object_.get()) || !isAlive(mesh_.get()) || !isAlive(material.get())) { LOGE("couldn't make the menu"); return false; }
    call(dontDestroy, nullptr, object_.get());
    auto* filter = call(goAddComponent, object_.get(), il2cpp::typeObject(filterClass));
    auto* renderer = call(goAddComponent, object_.get(), il2cpp::typeObject(meshRendererClass));
    if (!isAlive(filter) || !isAlive(renderer)) { LOGE("couldn't show the menu"); return false; }
    call(filterMesh, filter, mesh_.get());
    call(rendererSetMaterial, renderer, material.get());
    call(rendererOrder, renderer, 32000);
    transform_ = il2cpp::Ref(call(goGetTransform, object_.get()));
    return true;
}
bool Panel::alive() const { return isAlive(object_.get()) && isAlive(mesh_.get()); }

void Panel::setMesh(PanelMesh const& m) {
    auto* mesh = mesh_.get();
    if (!isAlive(mesh)) return;
    auto *at = list(at_, vec3Class, m.at), *uv = list(uv_, vec2Class, m.uv), *triangles = list(triangles_, intClass, m.triangles);
    if (!at || !uv || !triangles) return;
    call(meshAt, mesh, at);
    call(meshUv, mesh, uv);
    setColors(mesh, color_, m.color);
    setTriangles(mesh, triangles);
}
void Panel::setPose(Pose p, float scale) {
    auto* t = transform_.get();
    if (!isAlive(t)) return;
    call(trSetPos, t, p.pos);
    call(trSetRot, t, p.rot);
    call(trSetScale, t, Vec3{scale, scale, scale});
}
void Panel::setVisible(bool on) {
    if (auto* o = object_.get(); isAlive(o)) call(goSetActive, o, on);
}

bool Model::create(Look look, Picture const& picture, PanelMesh const& mesh) {
    destroy();
    static std::vector<std::pair<Picture const*, il2cpp::Ref>> pictures;
    auto known = std::find_if(pictures.begin(), pictures.end(), [&picture](auto& p) { return p.first == &picture; });
    if (known == pictures.end()) known = pictures.insert(pictures.end(), {&picture, il2cpp::Ref()});
    if (!isAlive(known->second.get())) known->second = il2cpp::Ref(makePicture(picture.pixels.data(), picture.width, picture.height));
    auto* shader = look == Solid ? findShader({"Universal Render Pipeline/Unlit", "Unlit/Texture"}) : findShader({"Sprites/Default", "UI/Default"});
    if (!shader || !isAlive(known->second.get())) return false;

    material_ = il2cpp::Ref(il2cpp::newObject(materialClass));
    call(materialCtor, material_.get(), shader);
    mesh_ = il2cpp::Ref(il2cpp::newObject(meshClass));
    call(meshCtor, mesh_.get());
    object_ = il2cpp::Ref(il2cpp::newObject(goClass));
    call(goCtor, object_.get());
    if (!isAlive(object_.get()) || !isAlive(mesh_.get()) || !isAlive(material_.get())) { destroy(); return false; }
    call(materialTexture, material_.get(), known->second.get());
    call(meshDynamic, mesh_.get());
    auto* filter = call(goAddComponent, object_.get(), il2cpp::typeObject(filterClass));
    auto* renderer = call(goAddComponent, object_.get(), il2cpp::typeObject(meshRendererClass));
    if (!isAlive(filter) || !isAlive(renderer)) { destroy(); return false; }
    call(filterMesh, filter, mesh_.get());
    call(rendererSetMaterial, renderer, material_.get());
    transform_ = il2cpp::Ref(call(goGetTransform, object_.get()));
    setMesh(mesh);
    return true;
}
bool Model::alive() const { return isAlive(object_.get()) && isAlive(mesh_.get()) && isAlive(material_.get()); }
void Model::destroy() {
    for (auto* r : {&object_, &mesh_, &material_}) destroyObject(r->get());
    *this = Model();
}
void Model::setMesh(PanelMesh const& m) {
    auto* mesh = mesh_.get();
    if (!isAlive(mesh)) return;
    auto *at = list(at_, vec3Class, m.at), *uv = list(uv_, vec2Class, m.uv), *triangles = list(triangles_, intClass, m.triangles);
    if (!at || !uv || !triangles) return;
    call(meshAt, mesh, at);
    call(meshUv, mesh, uv);
    if (!m.color.empty()) setColors(mesh, color_, m.color);
    setTriangles(mesh, triangles);
}
void Model::setPoints(std::vector<Vec3> const& at) {
    if (auto* mesh = mesh_.get(); isAlive(mesh) && il2cpp::arrayLength(at_.get()) == at.size()) call(meshAt, mesh, list(at_, vec3Class, at));
}
void Model::setUv(std::vector<Vec2> const& uv) {
    if (auto* mesh = mesh_.get(); isAlive(mesh) && il2cpp::arrayLength(at_.get()) == uv.size()) call(meshUv, mesh, list(uv_, vec2Class, uv));
}
void Model::setColor(Color c) {
    if (auto* m = material_.get(); isAlive(m)) call(materialSetColor, m, c);
}

namespace {
Il2CppObject* partOf(Il2CppObject* r, C type) {
    auto* go = r && type ? call(componentGetObject, r) : nullptr;
    auto* found = go ? call(goGetComponent, go, il2cpp::typeObject(type)) : nullptr;
    return isAlive(found) ? found : nullptr;
}
Il2CppObject* boneTransform(Bone b, int who) {
    static il2cpp::Ref mine;
    if (b == Bone::World || !has(Need::Body)) return nullptr;
    auto* s = who == kMe ? nullptr : find(who);
    if (who != kMe && !s) return nullptr;
    auto& bender = s ? s->bender : mine;
    if (!isAlive(bender.get())) bender = il2cpp::Ref(partOf(rigOf(who), bendClass));
    auto* t = field<Il2CppObject*>(bender.get(), boneFields[static_cast<size_t>(b) - 1]);
    return isAlive(t) ? t : nullptr;
}
}
std::optional<Pose> bone(Bone b, int who) { return poseOf(boneTransform(b, who)); }
float monkeySize(int who) {
    auto* t = boneTransform(Bone::Torso, who);
    float s = t ? get<Vec3>(trGetLossyScale, t).value_or(Vec3{1, 1, 1}).y : 1;
    return s > 0.01f ? s : 1;
}
bool Model::attach(Bone b, int who) {
    auto *t = transform_.get(), *to = boneTransform(b, who);
    if (!isAlive(t) || (b != Bone::World && !to)) return false;
    call(trSetParent, t, to, false);
    return true;
}
void Model::setPose(Pose p, Vec3 size) {
    auto* t = transform_.get();
    if (!isAlive(t)) return;
    call(trSetLocalPos, t, p.pos);
    call(trSetLocalRot, t, p.rot);
    call(trSetScale, t, size);
}

namespace {
bool active(Il2CppObject* go) { return get<bool>(goGetActive, go).value_or(false); }
Il2CppObject* findObject(char const* path) {
    auto* go = call(goFind, nullptr, il2cpp::newString(path));
    return isAlive(go) ? go : nullptr;
}
Il2CppObject* childOf(Il2CppObject* transform, char const* path) {
    auto* t = isAlive(transform) ? call(trFind, transform, il2cpp::newString(path)) : nullptr;
    return isAlive(t) ? t : nullptr;
}
class Items {
public:
    explicit Items(Il2CppObject* from) {
        static std::vector<std::pair<C, M>> known;
        if (!from) return;
        auto* type = il2cpp::classOf(from);
        auto k = std::find_if(known.begin(), known.end(), [type](auto& p) { return p.first == type; });
        if (k == known.end()) k = known.insert(known.end(), {type, il2cpp::findMethod(type, "ToArray")});
        array_ = il2cpp::Ref(k->second ? call(k->second, from) : from);
        count_ = il2cpp::arrayLength(array_.get());
    }
    size_t size() const { return count_; }
    Il2CppObject* operator[](size_t i) const { return static_cast<Il2CppObject**>(il2cpp::arrayData(array_.get()))[i]; }

private:
    il2cpp::Ref array_;
    size_t count_ = 0;
};
Il2CppObject* findAll(C type) {
    auto* t = il2cpp::typeObject(type);
    int inactive = 1, unsorted = 0;
    return findAll3 ? call(findAll3, nullptr, t, inactive, unsorted) : findAll2 ? call(findAll2, nullptr, t, unsorted) : call(findAll1, nullptr, t);
}
Il2CppObject* cosmeticsOf(Il2CppObject* monkey) { return getCosmetics ? call(getCosmetics, monkey) : field<Il2CppObject*>(monkey, cosmeticsField); }
struct Hidden {
    std::vector<il2cpp::Ref> items;
    void hide(Il2CppObject* go) {
        if (!isAlive(go) || !active(go)) return;
        if (std::none_of(items.begin(), items.end(), [go](auto& r) { return r.get() == go; })) items.emplace_back(go);
        call(goSetActive, go, false);
    }
    void show() {
        for (auto& r : items) if (isAlive(r.get())) call(goSetActive, r.get(), true);
        items.clear();
    }
} leaves, cosmetics;
}

void setSnow(bool on) {
    static il2cpp::Ref snow, flakes, script;
    static bool was[2]{};
    if (!on) {
        if (isAlive(flakes.get())) call(goSetActive, flakes.get(), was[1]);
        if (isAlive(snow.get())) call(goSetActive, snow.get(), was[0]);
        if (isAlive(script.get())) call(behaviourSetEnabled, script.get(), true);
        for (auto* r : {&snow, &flakes, &script}) r->reset();
        return;
    }
    bool fresh = !isAlive(snow.get());
    if (fresh) {
        auto* weather = findObject("Environment Objects/LocalObjects_Prefab/Forest/Environment/WeatherDayNight");
        auto* found = weather ? childOf(call(goGetTransform, weather), "snow") : nullptr;
        if (!found) return;
        auto* partic = childOf(found, "snow partic");
        snow = il2cpp::Ref(call(componentGetObject, found));
        flakes = il2cpp::Ref(partic ? call(componentGetObject, partic) : nullptr);
        script = il2cpp::Ref(ambienceClass ? call(goGetComponent, snow.get(), il2cpp::typeObject(ambienceClass)) : nullptr);
        was[0] = active(snow.get());
        was[1] = isAlive(flakes.get()) && active(flakes.get());
    }
    if (isAlive(script.get())) call(behaviourSetEnabled, script.get(), false);
    call(goSetActive, snow.get(), true);
    if (isAlive(flakes.get())) call(goSetActive, flakes.get(), true);
}

void hideLeaves(bool on) {
    if (!on) { leaves.show(); return; }
    for (auto* path : {"Environment Objects/LocalObjects_Prefab/Forest", "RankedMain/Ranked_Layout/Ranked_Forest_prefab"}) {
        auto* map = findObject(path);
        auto* t = map ? call(goGetTransform, map) : nullptr;
        int count = t ? get<int>(trChildCount, t).value_or(0) : 0;
        std::vector<std::pair<std::string, std::vector<il2cpp::Ref>>> named;
        for (int i = 0; i < count; i++) {
            auto* child = call(trGetChild, t, i);
            auto* label = isAlive(child) ? call(objName, child) : nullptr;
            std::string name = label ? il2cpp::toString(label) : "";
            if (!name.starts_with("UnityTempFile")) continue;
            auto same = std::find_if(named.begin(), named.end(), [&name](auto& n) { return n.first == name; });
            if (same == named.end()) named.emplace_back(name, std::vector<il2cpp::Ref>()), same = named.end() - 1;
            same->second.emplace_back(call(componentGetObject, child));
        }
        auto last = std::find_if(named.rbegin(), named.rend(), [](auto& n) { return n.second.size() == 3; });
        if (last != named.rend()) for (auto& go : last->second) leaves.hide(go.get());
    }
}

void setAmbience(bool on) {
    static std::vector<il2cpp::Ref> quiet;
    if (on) {
        for (auto& r : quiet) if (isAlive(r.get())) call(behaviourSetEnabled, r.get(), true);
        quiet.clear();
        return;
    }
    Items scripts(findAll(ambienceClass));
    for (size_t i = 0; i < scripts.size(); i++) {
        auto* script = scripts[i];
        if (!isAlive(script)) continue;
        if (std::none_of(quiet.begin(), quiet.end(), [script](auto& r) { return r.get() == script; })) quiet.emplace_back(script);
        call(behaviourSetEnabled, script, false);
        Items sources(field<Il2CppObject*>(script, ambienceSources));
        for (size_t n = 0; n < sources.size(); n++) if (isAlive(sources[n])) call(sourceSetVolume, sources[n], 0.0f);
    }
}

void hideCosmetics(bool on) {
    if (!on) { cosmetics.show(); return; }
    auto* r = singleton(localRig);
    if (!r) return;
    auto* cam = field<Il2CppObject*>(r, rigCamera);
    auto* onCamera = isAlive(cam) ? childOf(call(goGetTransform, cam), "HeadCosmetics") : nullptr;
    auto* onHead = childOf(call(componentGetTransform, r), "rig/head");
    Items all(cosmeticsOf(r));
    for (size_t i = 0; i < all.size(); i++) {
        auto* go = all[i];
        if (!isAlive(go) || !active(go)) continue;
        auto* parent = call(trGetParent, call(goGetTransform, go));
        if (parent && (parent == onCamera || parent == onHead)) cosmetics.hide(go);
    }
}

void setSkyColor(std::optional<Color> c) {
    static il2cpp::Ref renderer, old, paint;
    if (!c) {
        if (isAlive(renderer.get()) && isAlive(old.get())) call(rendererSetMaterial, renderer.get(), old.get());
        destroyObject(paint.get());
        for (auto* r : {&renderer, &old, &paint}) r->reset();
        return;
    }
    if (!isAlive(renderer.get())) {
        static int wait = 0;
        if (wait-- > 0) return;
        wait = 60;
        auto* sky = findObject("Environment Objects/LocalObjects_Prefab/Standard Sky");
        auto* found = sky ? call(goGetComponent, sky, il2cpp::typeObject(rendererClass)) : nullptr;
        if (!isAlive(found)) return;
        wait = 0;
        renderer = il2cpp::Ref(found);
        old = il2cpp::Ref();
    }
    if (!isAlive(paint.get())) {
        auto* shader = findShader({"Universal Render Pipeline/Unlit"});
        if (!shader) return;
        paint = il2cpp::Ref(il2cpp::newObject(materialClass));
        call(materialCtor, paint.get(), shader);
    }
    call(materialSetColor, paint.get(), *c);
    auto* now = call(rendererGetShared, renderer.get());
    if (now == paint.get()) return;
    old = il2cpp::Ref(now);
    call(rendererSetMaterial, renderer.get(), paint.get());
}

void hideMonkey(bool on, int who) {
    if (who == kMe) monkeyHidden = on;
    else for (auto& s : seen) if (s.who == who) s.hidden = on;
    if (auto* r = rigOf(who)) showBody(r, !on);
}
float voice(int who) {
    static il2cpp::Ref mine;
    auto* s = who == kMe ? nullptr : find(who);
    if (who != kMe && !s) return 0;
    auto& listener = s ? s->voice : mine;
    if (!isAlive(listener.get())) listener = il2cpp::Ref(partOf(rigOf(who), voiceClass));
    return field<float>(listener.get(), voiceField);
}
Color monkeyColor(int who) {
    Color c = field<Color>(rigOf(who), rigColor, Color{0.45f, 0.3f, 0.2f, 1});
    return {c.r, c.g, c.b, 1};
}

std::string nickname() { return il2cpp::toString(call(photonName, nullptr)); }
float worldGravity() { return get<Vec3>(physicsGravity, nullptr).value_or(Vec3{}).y; }
float timeScale() { return get<float>(timeGetScale, nullptr).value_or(1); }
int ping() { return get<int>(photonPing, nullptr).value_or(0); }

namespace {
struct Kind { std::string id; il2cpp::Ref one; };
std::vector<Kind> kinds;
struct Shot { il2cpp::Ref object, catcher; };
std::vector<Shot> shots;
constexpr size_t kMostShots = 120;
std::string textOf(M m, Il2CppObject* o) { auto* s = call(m, o); return s ? il2cpp::toString(s) : ""; }
struct Throwable { std::string id; int index; Il2CppObject* prefab; };
constexpr int kMostKinds = 500;
std::vector<std::pair<int, il2cpp::Ref>> allowed;
size_t loading = 0;
int loadPause = 0;
char const* cantShow() {
    if (!throwClass || !throwPrefab || !throwIndex) return "SnowballThrowable";
    if (!dockField || !rightThrows) return "BodyDockPositions";
    if (!getHeld || !setHeld) return "RightThrowableProjectileIndex";
    if (!itemOfThrow || !itemOfGround) return "CosmeticsV2Spawner";
    if (!itemAllowed) return "IsItemAllowed";
    if (!loadItem || !itemsField) return "CosmeticItemRegistry";
    if (!trackShot) return "ProjectileTracker";
    return sendShot ? nullptr : "SendLaunchProjectile";
}
Il2CppObject* itemAt(M m, int i) {
    bool left = false;
    Il2CppObject* item = nullptr;
    void* args[]{&left, &i, &item};
    auto* found = il2cpp::invoke(m, nullptr, args).value;
    return found && *static_cast<bool*>(il2cpp::unboxRaw(found)) ? item : nullptr;
}
void findAllowed(Il2CppObject* r) {
    std::vector<std::string> ground;
    for (int i = 0; i < kMostKinds; i++) if (auto* item = itemAt(itemOfGround, i)) ground.push_back(il2cpp::toString(item));
    for (int i = 0; i < kMostKinds; i++) {
        auto* item = itemAt(itemOfThrow, i);
        if (!item || std::any_of(allowed.begin(), allowed.end(), [i](auto& a) { return a.first == i; })) continue;
        bool free = std::find(ground.begin(), ground.end(), il2cpp::toString(item)) != ground.end();
        if (free || get<bool>(itemAllowed, r, item).value_or(false)) allowed.emplace_back(i, il2cpp::Ref(item));
    }
}
void loadNext() {
    if (loading >= allowed.size() || --loadPause > 0) return;
    loadPause = 10;
    auto* r = singleton(localRig);
    if (auto* items = r ? field<Il2CppObject*>(r, itemsField) : nullptr) call(loadItem, items, allowed[loading++].second.get());
}
Il2CppObject* inHand(Il2CppObject* r, int index) {
    Items things(field<Il2CppObject*>(field<Il2CppObject*>(r, dockField), rightThrows));
    auto* go = index >= 0 && static_cast<size_t>(index) < things.size() ? things[static_cast<size_t>(index)] : nullptr;
    return isAlive(go) ? go : nullptr;
}
std::vector<Throwable> throwables() {
    std::vector<Throwable> all;
    auto* r = cantShow() ? nullptr : singleton(localRig);
    if (!r) return all;
    if (allowed.empty()) findAllowed(r);
    for (auto& [index, item] : allowed) {
        auto* go = inHand(r, index);
        auto* s = go ? call(goGetComponent, go, il2cpp::typeObject(throwClass)) : nullptr;
        if (!isAlive(s) || il2cpp::classOf(s) == growingClass) continue;
        auto* prefab = field<Il2CppObject*>(s, throwPrefab);
        if (isAlive(prefab)) all.push_back({textOf(goGetTag, prefab), index, prefab});
    }
    return all;
}
}
std::vector<Projectile> projectiles() {
    std::vector<Projectile> all;
    auto* pools = has(Need::Projectiles) ? singleton(poolsInstance) : nullptr;
    if (!pools) return all;
    kinds.clear();
    auto add = [&](Il2CppObject* go) {
        auto id = textOf(goGetTag, go);
        if (id.empty() || std::any_of(kinds.begin(), kinds.end(), [&id](auto& k) { return k.id == id; })) return;
        if (!get<bool>(poolThere, pools, go).value_or(false)) return;
        kinds.push_back({id, il2cpp::Ref(go)});
        all.push_back({id, textOf(objName, go)});
    };
    if (auto* r = cantShow() ? nullptr : singleton(localRig)) findAllowed(r);
    for (auto& t : throwables()) add(t.prefab);
    return all;
}
void launchProjectile(std::string const& id, Vec3 at, Vec3 vel) {
    auto* pools = has(Need::Projectiles) ? singleton(poolsInstance) : nullptr;
    auto kind = std::find_if(kinds.begin(), kinds.end(), [&id](auto& k) { return k.id == id; });
    if (!pools || kind == kinds.end() || !isAlive(kind->one.get())) return;
    if (!get<bool>(poolThere, pools, kind->one.get()).value_or(false)) return;
    if (shots.size() >= kMostShots) {
        auto& old = shots.front();
        if (isAlive(old.object.get()) && active(old.object.get())) call(poolPut, pools, old.object.get());
        if (isAlive(old.catcher.get())) call(behaviourSetEnabled, old.catcher.get(), true);
        shots.erase(shots.begin());
    }
    il2cpp::Ref go(call(poolTake, pools, kind->one.get(), at, Quat{}, true));
    if (!isAlive(go.get())) return;
    auto script = [&go](C type) {
        auto* s = type ? call(goGetComponent, go.get(), il2cpp::typeObject(type)) : nullptr;
        return isAlive(s) ? s : nullptr;
    };
    auto* shot = script(shotClass);
    il2cpp::Ref catcher(script(catchClass));
    if (catcher.get()) call(behaviourSetEnabled, catcher.get(), false);
    Il2CppObject* nobody = nullptr;
    if (shot) il2cpp::emptyNullable(shot, shotKnock);
    if (shot) call(shotLaunch, shot, at, vel, nobody, false, false, 0, monkeySize(), false, Color{1, 1, 1, 1});
    shots.push_back({std::move(go), std::move(catcher)});
}
namespace {
int held = -1, heldFrames = 0, heldLeft = 0, lookPause = 0, sentThrows = 0;
bool handFull = false;
std::string heldId, wantedId;
constexpr int kHeard = 30;
void letGo() {
    auto* r = held >= 0 ? singleton(localRig) : nullptr;
    if (r && get<int>(getHeld, r).value_or(-1) == held) {
        call(setHeld, r, -1);
        if (auto* go = inHand(r, held); go && active(go)) call(goSetActive, go, false);
    }
    held = -1, heldFrames = 0, heldId.clear();
}
}
void holdProjectile(std::string const& id) {
    auto* r = has(Need::Projectiles) && !cantShow() ? singleton(localRig) : nullptr;
    if (!r) return;
    heldLeft = 60;
    int now = get<int>(getHeld, r).value_or(-1);
    handFull = now >= 0 && now != held;
    if (handFull) { held = -1, heldFrames = 0, heldId.clear(); return; }
    if (held >= 0 && now != held) call(setHeld, r, held), heldFrames = 0;
    if (held >= 0 && id == heldId) return;
    if (id == wantedId && --lookPause > 0) return;
    wantedId = id, lookPause = 40;
    auto all = throwables();
    auto at = std::find_if(all.begin(), all.end(), [&id](auto& t) { return t.id == id; });
    if (at == all.end()) at = std::find_if(all.begin(), all.end(), [](auto& t) { return t.id.find("nowball") != std::string::npos; });
    if (at == all.end()) at = all.begin();
    if (at == all.end() || at->index == held) return;
    if (held < 0) heldFrames = 0;
    held = at->index, heldId = at->id;
    call(setHeld, r, held);
}
std::string lobbySees() {
    if (auto* gone = cantShow()) return std::string("Can't find ") + gone;
    if (handFull && heldLeft > 0) return "Your right hand is full";
    if (allowed.empty()) return "Nothing yet";
    if (held >= 0) return heldId + ", " + std::to_string(sentThrows) + " thrown";
    static size_t ready = 0;
    static int wait = 0;
    if (--wait < 0) wait = 30, ready = throwables().size();
    return std::to_string(ready) + " of " + std::to_string(allowed.size()) + " loaded";
}
bool throwForEveryone(Vec3 at, Vec3 vel) {
    if (held < 0 || heldFrames < kHeard || shots.empty() || !isAlive(shots.back().object.get())) return false;
    auto* shot = call(goGetComponent, shots.back().object.get(), il2cpp::typeObject(shotClass));
    auto number = isAlive(shot) ? get<int>(trackShot, nullptr, shot, vel, at, monkeySize()) : std::nullopt;
    if (!number) return false;
    constexpr int kRightHand = 2;
    uint8_t white = 255;
    call(sendShot, nullptr, at, vel, kRightHand, *number, false, white, white, white, white);
    sentThrows++;
    return true;
}
void tidyProjectiles() {
    loadNext();
    if (held >= 0) heldFrames++;
    if (heldLeft > 0 && --heldLeft == 0) letGo();
    std::erase_if(shots, [](Shot& s) {
        bool alive = isAlive(s.object.get());
        if (alive && active(s.object.get())) return false;
        if (alive && isAlive(s.catcher.get())) call(behaviourSetEnabled, s.catcher.get(), true);
        return true;
    });
}

namespace {
Il2CppObject* myself() {
    auto* me = call(photonMe, nullptr);
    auto* r = me ? nullptr : singleton(localRig);
    return r ? photonOf(r) : me;
}
Il2CppObject* tableOf(Il2CppObject* person) {
    if (!person) return nullptr;
    return playerNotes ? call(playerNotes, person) : field<Il2CppObject*>(person, playerNotesField);
}
std::string noteOf(Il2CppObject* person) {
    auto* table = tableOf(person);
    auto* key = il2cpp::newString(kNote);
    auto* value = table ? call(tableGet, table, key) : nullptr;
    if (!value || il2cpp::classOf(value) != il2cpp::classOf(key)) return "";
    return il2cpp::toString(value);
}
}
static void learnNotes() {
    static int waited = 0;
    if (waited++ % 200) return;
    auto* me = myself();
    if (!me) return;
    static C seenBefore;
    if (auto* c = il2cpp::classOf(me); c != seenBefore) seenBefore = playerClass = c, findNotes(c);
    if (auto* table = tableOf(me); table && !(tableClass && tableCtor && tableGet && tableSet)) findTable(il2cpp::classOf(table));
}
std::string othersDetails() {
    if (!othersMissing()) return "";
    return il2cpp::methodNames(!playerNotes && !playerNotesField ? playerClass : !playerSetNotes && !setMyNotes ? playerClass : tableClass);
}
void shareNote(std::string const& note) {
    if (!has(Need::Others)) return;
    auto* me = myself();
    il2cpp::Ref table(il2cpp::newObject(tableClass)), key(il2cpp::newString(kNote)), value(note.empty() ? nullptr : il2cpp::newString(note));
    Il2CppObject* none = nullptr;
    if (!me || !table.get()) return;
    call(tableCtor, table.get());
    call(tableSet, table.get(), key.get(), note.empty() ? none : value.get());
    if (playerSetNotes) call(playerSetNotes, me, table.get(), none, none);
    else call(setMyNotes, nullptr, table.get());
}
std::string sharedNote() { return has(Need::Others) ? noteOf(myself()) : ""; }
std::optional<Body> body(int who) {
    auto* r = rigOf(who);
    auto p = rigTransforms(r);
    if (!p) return std::nullopt;
    auto head = poseOf(p->head), left = poseOf(p->left), right = poseOf(p->right);
    if (!head || !left || !right) return std::nullopt;
    auto controller = [r, size = monkeySize(who)](Pose hand, size_t i) {
        auto* map = field<Il2CppObject*>(r, rigParts[i]);
        auto turn = field<Vec3>(map, mapTwist), shift = field<Vec3>(map, mapShift);
        return Pose{hand.pos - rotate(hand.rot, shift) * size, hand.rot * inverse(euler(turn.x, turn.y, turn.z))};
    };
    return Body{*head, controller(*left, 1), controller(*right, 2)};
}
uintptr_t rigMark(int who) { return reinterpret_cast<uintptr_t>(rigOf(who)); }
static int around_ = 0;
int othersAround() { return around_; }
static std::vector<TagPlayer> playersIn(Il2CppObject* g) {
    std::vector<TagPlayer> all;
    if (!g) return all;
    for (auto& s : seen) {
        int who = around(s) ? actorOf(s.rig) : -1;
        auto* person = who > 0 ? personOf(s.rig) : nullptr;
        auto parts = person ? rigTransforms(s.rig) : std::nullopt;
        if (!parts) continue;
        auto head = poseOf(parts->head), hand = poseOf(parts->right), left = poseOf(parts->left);
        if (head && hand && left) all.push_back({who, head->pos, get<bool>(tagHas, g, person).value_or(false), hand->pos, left->pos});
    }
    return all;
}
static Il2CppObject* personNow(int who) {
    for (auto& s : seen) if (who > 0 && around(s) && actorOf(s.rig) == who) return personOf(s.rig);
    return nullptr;
}
std::vector<TagPlayer> tagPlayers() { return playersIn(agreeRound()); }
std::vector<TagPlayer> taggedAround() {
    auto all = playersIn(lobbyInfo().inRoom.value_or(false) ? tagRound() : nullptr);
    std::erase_if(all, [](auto& p) { return !p.tagged; });
    return all;
}
bool tagOther(int who, bool on) {
    auto* g = hosting() ? agreeRound() : nullptr;
    auto* person = g ? personNow(who) : nullptr;
    return person && setTagged(g, person, on);
}
bool touchTag(int who) {
    if (!has(Need::Tagging) || !amTagged().value_or(false)) return false;
    auto me = head();
    for (auto& p : tagPlayers()) {
        if (p.who != who || p.tagged || !me || length(p.at - me->pos) > 1.5f) continue;
        auto* person = personNow(who);
        void* args[]{person};
        return person && invoke(sendTag, nullptr, args).ok;
    }
    return false;
}
std::vector<Note> notes() {
    std::vector<Note> all;
    around_ = 0;
    std::erase_if(seen, [](Seen const& s) { return shown.frame - s.frame > 300 || !isAlive(s.rig); });
    if (!has(Need::Others)) return all;
    if (!has(Need::Rig)) {
        static int looked = 0;
        if (looked++ % 4 == 0) {
            Items rigs(findAll(rigClass));
            for (size_t i = 0; i < rigs.size(); i++) if (auto* r = rigs[i]; r && !isMine(r)) see(r);
        }
    }
    auto known = [&all](int who) { return std::any_of(all.begin(), all.end(), [who](auto& n) { return n.who == who; }); };
    if (auto* list = photonOthers && photonActor ? call(photonOthers, nullptr) : nullptr) {
        Items people(list);
        for (size_t i = 0; i < people.size(); i++) {
            int who = people[i] ? get<int>(photonActor, people[i]).value_or(-1) : -1;
            if (who > 0) all.push_back({who, noteOf(people[i])});
        }
    }
    auto* room = call(photonRoom, nullptr);
    for (auto& s : seen) {
        if (!around(s)) continue;
        int who = actorOf(s.rig);
        if (who != s.who && s.hidden) s.hidden = false, showBody(s.rig, true);
        s.who = who;
        if (who <= 0 || known(who)) continue;
        auto* player = photonOf(s.rig);
        if (!player && room) player = call(roomPlayer, room, who, false);
        all.push_back({who, noteOf(player)});
    }
    around_ = static_cast<int>(all.size());
    std::erase_if(all, [](auto& n) { return n.text.empty(); });
    return all;
}

std::vector<Zone> zones(ZoneKind kind) {
    std::vector<Zone> all;
    auto add = [&all](Il2CppObject* t) {
        auto pose = poseOf(t);
        auto size = pose ? get<Vec3>(trGetLossyScale, t) : std::nullopt;
        if (size && all.size() < 150) all.push_back({*pose, *size});
    };
    if (kind == ZoneKind::Wind) {
        Items winds(findAll(windClass));
        for (size_t i = 0; i < winds.size(); i++) if (isAlive(winds[i])) add(call(componentGetTransform, winds[i]));
        return all;
    }
    auto* parent = findObject(kind == ZoneKind::Map ? "Environment Objects/TriggerZones_Prefab/ZoneTransitions_Prefab" : "Environment Objects/TriggerZones_Prefab/JoinRoomTriggers_Prefab");
    auto* t = parent ? call(goGetTransform, parent) : nullptr;
    int count = t ? get<int>(trChildCount, t).value_or(0) : 0;
    for (int i = 0; i < count; i++)
        if (auto* child = call(trGetChild, t, i); isAlive(child) && active(call(componentGetObject, child))) add(child);
    return all;
}

}
