# Plugin System Architecture (Step 9)

Design for long-term scalability: C++ plugins, scripting, and WebSocket remote control. This is how OBS became an ecosystem.

## Extension Points (Already in Place)

| Extension Point | Mechanism | Plugin Use |
|-----------------|------------|------------|
| **Source types** | `SourceFactory::create()` | Register new source types |
| **Video filters** | `FilterFactory::createVideoFilter()` | Register new filter types |
| **Audio filters** | `AudioCapture::addFilter()` | Inject filter chain items |

## 1. C++ Plugins

### Interface

```cpp
namespace Core {

class IPlugin {
public:
    virtual ~IPlugin() = default;
    virtual QString id() const = 0;
    virtual QString name() const = 0;
    virtual QString version() const = 0;
    virtual void init(IPluginHost* host) = 0;
    virtual void shutdown() = 0;
};

class IPluginHost {
public:
    virtual void registerSourceType(const QString& typeId, 
        std::function<std::shared_ptr<Source>(const QString&, const QMap<QString,QVariant>&)> factory) = 0;
    virtual void registerVideoFilter(const QString& typeId,
        std::function<std::shared_ptr<VideoFilter>()> factory) = 0;
    virtual void registerAudioFilter(const QString& typeId,
        std::function<std::shared_ptr<AudioFilter>()> factory) = 0;
    virtual void subscribe(const QString& event, std::function<void(const QVariantMap&)> cb) = 0;
    virtual void emitEvent(const QString& event, const QVariantMap& data) = 0;
};
}
```

### Loading

- **macOS**: `dlopen()` / `dlsym()` for `.dylib` plugins
- **Windows**: `LoadLibrary()` / `GetProcAddress()` for `.dll`
- **Linux**: `dlopen()` for `.so`  
- **Plugin directory**: `~/Library/Application Support/OBX LIVESTREAM/plugins/` (macOS)
- **Entry point**: `extern "C" IPlugin* obx_create_plugin()`

### Safety

- Load plugins in separate process or sandbox (optional)
- Version API compatibility check
- Plugin disable on crash

---

## 2. Python / Lua Scripting

### Embedding Options

| Language | Library | Use Case |
|----------|---------|----------|
| **Python** | `pybind11` + embedded interpreter | Automation, data pipelines |
| **Lua** | `sol2` or `lua.hpp` | Lightweight, OBS-style |

### Script Hooks

```lua
-- Example: Lua script
function on_scene_change(scene_id, scene_name)
    log("Scene changed to " .. scene_name)
end

function on_stream_start()
    set_source_visibility("logo", true)
end

function every_frame()
    -- Called each render (use sparingly)
end
```

### Exposed API (Script → Host)

```cpp
// Conceptual script API
obx.get_scenes()           -> list of scene IDs
obx.get_program_scene()    -> current program scene ID
obx.set_program_scene(id)  -> switch scene
obx.get_sources(scene_id)  -> list of source IDs
obx.set_source_visibility(source_id, visible)
obx.start_recording()
obx.stop_recording()
obx.start_streaming()
obx.stop_streaming()
obx.get_audio_pts_ms()     -> master clock
obx.log(message)
```

### File Location

- `~/Library/Application Support/OBX LIVESTREAM/scripts/` (macOS)
- Auto-load `init.lua` or `init.py` on startup

---

## 3. WebSocket Remote Control

### Protocol

- **Port**: Configurable (e.g. 4455)
- **Auth**: Optional token in query string or first message
- **Format**: JSON-RPC 2.0 or simple JSON

### Request/Response

```json
// Request
{"jsonrpc":"2.0","id":1,"method":"sceneSwitch","params":{"sceneId":"abc-123"}}

// Response
{"jsonrpc":"2.0","id":1,"result":null}
```

### Commands (RPC methods)

| Method | Params | Description |
|--------|--------|-------------|
| `sceneSwitch` | `sceneId` | Set program scene |
| `sceneList` | - | List scenes |
| `sourceList` | `sceneId` | List sources in scene |
| `sourceSetVisibility` | `sourceId`, `visible` | Toggle source |
| `recordingStart` | - | Start recording |
| `recordingStop` | - | Stop recording |
| `streamingStart` | - | Start stream |
| `streamingStop` | - | Stop stream |
| `getStats` | - | FPS, CPU, drops |

### Events (Server → Client)

```json
{"event":"sceneChanged","data":{"sceneId":"...","sceneName":"..."}}
{"event":"recordingStarted","data":{}}
{"event":"streamingStarted","data":{}}
{"event":"frameDropped","data":{"count":1}}
```

### Use Cases

- Stream control from phone/tablet
- Bot integration (Twitch/YouTube)
- Home automation (Home Assistant)
- Multi-PC setup (control from separate machine)

---

## Implementation Order

1. **Phase 1** (foundation): `IPluginHost` with `registerSourceType` / `registerVideoFilter`; wire to existing `SourceFactory` and `FilterFactory`.
2. **Phase 2**: WebSocket server (single-threaded, Qt `QWebSocketServer`); minimal RPC dispatch.
3. **Phase 3**: Lua scripting (small, fast); OBS-style scripting.
4. **Phase 4**: C++ plugin loading (`dlopen`); dynamic `.dylib` loading.
5. **Phase 5**: Python (optional); `pybind11` if needed.

---

## Security Considerations

- **WebSocket**: Bind to localhost by default; optional auth token.
- **Scripts**: No file system access by default; sandboxed.
- **Plugins**: Load from user plugin dir only; verify signatures (optional).
