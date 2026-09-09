# Shader edit and replay

Use the persistent MCP session for a replay experiment. `renderdoc-cli` opens and closes a capture for each invocation, so a shader ID built by one CLI process cannot be carried into a later replace/export process.

1. Select the event/stage and inspect the original reflection/disassembly, bindings, and relevant constants. Export the baseline and retain numeric values for the symptom.
2. Call `shader_encodings` and choose an encoding it actually reports. Obtain suitable source from the project or another available source; disassembly is not automatically compilable high-level source.
3. Call `shader_build` with `source`, `stage`, `encoding`, and the correct `entry`. Inspect `warnings` and require a nonzero `shaderId` before replacement; ID 0 is a compile failure even when the tool call completed. Match the encoding to the data: GLSL/HLSL text is not SPIR-V binary. Preserve the shader's resource and stage interface unless the experiment intentionally changes it.
4. Use the returned numeric `shaderId` in `shader_replace` with `eventId` and `stage`, in the same MCP session.
5. Navigate to the relevant writer with `goto_event`, export, inspect the image, and repeat the original numeric check. Inspect downstream outputs when the shader feeds later work.
6. Call `shader_restore` with `eventId` and `stage`, or `shader_restore_all` to restore replacements and free built resources. Clean up even when a later analysis step fails.

Replacement affects every draw that shares the original shader, not only the event used to identify it. Choose observations that account for that scope. A shader ID is a replay-session resource, not a durable identifier or application build artifact.

Treat a successful compile as compile evidence. Treat an improved replay as evidence for the tested hypothesis under that capture. It does not modify application source or establish a working packaged/runtime fix.
