from pathlib import Path
Import("env", "pio_lib_builder")
env.Append(LIBPATH=[str(Path(pio_lib_builder.path) / "src/esp32s3")], LIBS=["tickey_panel"])
