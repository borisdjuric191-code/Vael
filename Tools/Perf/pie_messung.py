# Test game in the editor (like Boris plays): opens, starts Play after 25 s, profiles 40 s, dumps memory, quits.
# Environment VAEL_ATLAS=8192 forces the old big Lumen atlas for a before/after comparison.
import unreal, time, os
t0 = time.time(); st = {"s": 0}
atlas = os.environ.get("VAEL_ATLAS", "")
def cmd(c): unreal.SystemLibrary.execute_console_command(None, c)
if atlas: cmd("r.LumenScene.SurfaceCache.AtlasSize " + atlas)
# The editor drops to 3 frames a second in the background; switch that off for this run only (not saved)
try:
    perf = unreal.get_default_object(unreal.load_class(None, "/Script/UnrealEd.EditorPerformanceSettings"))
    perf.set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception as ex:
    unreal.log_warning("PIE_MESSUNG Drossel: %s" % ex)
S = float(os.environ.get("VAEL_PIE_START", "25"))
def tick(dt):
    e = time.time() - t0
    if st["s"] == 0 and e > S:
        unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_begin_play(); st["s"] = 1
    elif st["s"] == 1 and e > S + 15:
        if atlas: cmd("r.LumenScene.SurfaceCache.AtlasSize " + atlas)
        st["s"] = 2
    elif st["s"] == 2 and e > S + 30:
        cmd("CsvProfile Start"); st["s"] = 3
    elif st["s"] == 3 and e > S + 65:
        cmd("CsvProfile Stop"); cmd("rhi.DumpMemory"); cmd("memreport -full"); st["s"] = 4
    elif st["s"] == 4 and e > S + 75:
        unreal.log_warning("PIE_MESSUNG fertig"); unreal.SystemLibrary.quit_editor(); st["s"] = 5
unreal.register_slate_post_tick_callback(tick)
