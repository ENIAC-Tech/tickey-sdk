# TICKEY examples

The [model and recipient restrictions](../docs/ai-development.md#check-the-model-and-recipients)
also apply to ENIAC's examples when copied into another project.

Use [starter](starter/README.md) for a new application. Keep it portable when
copied out of the SDK. Its [local instructions](starter/AGENTS.md) explain the
three build entry points.

In a source checkout, `arduino/` holds sketches, `platformio/` holds projects
that reuse those sketches, and `idf/` holds native ESP-IDF projects. The packaged
Arduino library places sketches directly in `examples/`. Change the shared code
once and build each affected entry point.

- Keep `HelloTickey` and `hello` usable with only the display and buttons.
- Keep `ExternalFlash` and `external_flash` safe to run on existing volumes.
  A missing optional device is an expected case.
- Keep [factory-test](../docs/factory-test.md) interactive. Distinguish a refresh
  returning `ESP_OK` from someone checking the image. Never synthesize a pass
  on timeout. Preserve the deliberate opt-in for write tests.
- Include `<Tickey.h>`, check errors, and explain what the user should see
  on screen or at 115200 baud. Keep board settings consistent with the
  [toolchain table](../docs/status.md).
- Build outside the example source tree when possible. Keep generated files,
  credentials and machine-specific paths out of examples. For each new example,
  verify a copy from the appropriate archive as well as the checkout.
