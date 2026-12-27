# Images

The screenshots are rendered without a DAW, with the demo project in `Tools/Snapshot.cpp`. Regenerate them after any change to the interface:

```sh
cmake --build build --config Release --target RackMorphSnapshot
build/RackMorphSnapshot_artefacts/Release/RackMorphSnapshot docs/manual/images
```

File names are `<chapter number>-<what>.png`.
