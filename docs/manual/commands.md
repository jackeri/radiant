# Commands and shortcuts

All commands, by menu. **Edit > Shortcuts...** changes the keys and finds a command by its name or its keys;
**Edit > Command Palette...** runs any of them. On a Mac, Ctrl is Cmd and Alt is Option, except in Ctrl+Tab.

This page is made from the source by `docs/tools/command_reference.py`: do not edit it.

## File menu

| Menu item | Keys | Command |
|---|---|---|
| New Map |  | `NewMap` |
| Open... | **Ctrl+O** | `OpenMap` |
| Import... |  | `ImportMap` |
| Save | **Ctrl+S** | `SaveMap` |
| Save as... |  | `SaveMapAs` |
| Save selected... |  | `SaveSelected` |
| Save region... |  | `SaveRegion` |
| Pointfile |  | `TogglePointfile` |
| Exit |  | `Exit` |

## Edit menu

| Menu item | Keys | Command |
|---|---|---|
| Undo | **Ctrl+Z** | `Undo` |
| Redo | **Ctrl+Shift+Z** | `Redo` |
| Copy | **Ctrl+C** | `Copy` |
| Paste | **Ctrl+V** | `Paste` |
| Paste To Camera | **Shift+V** | `PasteToCamera` |
| Move To Camera | **Ctrl+Shift+V** | `MoveToCamera` |
| Duplicate | **Space** | `CloneSelection` |
| Duplicate, make unique | **Shift+Space** | `CloneSelectionAndMakeUnique` |
| Delete | **Z** | `DeleteSelection` |
| Clear Selection | **C** | `UnSelectSelection` |
| Invert Selection | **I** | `InvertSelection` |
| Select inside |  | `SelectInside` |
| Select touching |  | `SelectTouching` |
| Search Entities... |  | `SearchEntities` |
| Select All Of Type | **Shift+A** | `SelectAllOfType` |
| Select Textured | **Ctrl+Shift+A** | `SelectTextured` |
| Expand Selection To Primitives | **Ctrl+E** | `ExpandSelectionToPrimitives` |
| Expand Selection To Entities | **Shift+E** | `ExpandSelectionToEntities` |
| Expand Selection To Layers | **Ctrl+Q** | `ExpandSelectionToLayers` |
| Select Connected Entities | **Ctrl+Shift+E** | `SelectConnectedEntities` |
| Group > Group Selected... | **Ctrl+Shift+G** | `GroupCreate` |
| Group > Ungroup | **Ctrl+Alt+G** | `GroupUngroup` |
| Group > Rename... |  | `GroupRename` |
| Group > Open |  | `GroupOpen` |
| Group > Close |  | `GroupClose` |
| Group > Make Linked Copy | **Ctrl+Alt+D** | `GroupLinkedCopy` |
| Group > Select Linked Copies |  | `GroupSelectLinked` |
| Group > Unlink |  | `GroupUnlink` |
| Command Palette... | **Alt+P** | `CommandPalette` |
| Shortcuts... | **Ctrl+Shift+P** | `Shortcuts` |
| Preferences... | **P** | `Preferences` |

## View menu

| Menu item | Keys | Command |
|---|---|---|
| Filter > World | **Alt+1** | `FilterWorldBrushes` |
| Filter > Entities | **Alt+2** | `FilterEntities` |
| Filter > Areaportals | **Alt+3** | `FilterAreaportals` |
| Filter > Translucent | **Alt+4** | `FilterTranslucent` |
| Filter > Liquids | **Alt+5** | `FilterLiquids` |
| Filter > Caulk | **Alt+6** | `FilterCaulk` |
| Filter > Clips | **Alt+7** | `FilterClips` |
| Filter > Paths | **Alt+8** | `FilterPaths` |
| Filter > Clusterportals | **Alt+9** | `FilterClusterportals` |
| Filter > Lights | **Alt+0** | `FilterLights` |
| Filter > Structural | **Ctrl+Shift+D** | `FilterStructural` |
| Filter > Lightgrid |  | `FilterLightgrid` |
| Filter > Patches | **Ctrl+P** | `FilterPatches` |
| Filter > Details | **Ctrl+D** | `FilterDetails` |
| Filter > Hints | **Ctrl+H** | `FilterHintsSkips` |
| Filter > Models | **Shift+M** | `FilterModels` |
| Filter > Triggers | **Ctrl+Shift+T** | `FilterTriggers` |
| Filter > Botclips | **Alt+M** | `FilterBotClips` |
| Filter > Decals | **Shift+D** | `FilterDecals` |
| Filter > FuncGroups |  | `FilterFuncGroups` |
| Filter > Point Entities |  | `FilterPointEntities` |
| Filter > Sky |  | `FilterSky` |
| Filter > Invert filters |  | `InvertFilters` |
| Filter > Reset filters |  | `ResetFilters` |
| Layout > Default |  | `ViewLayoutDefault` |
| Layout > Regular |  | `ViewLayoutRegular` |
| Layout > Regular Left |  | `ViewLayoutRegularLeft` |
| Layout > Split (4 views) |  | `ViewLayoutSplit` |
| Layout > Floating views |  | `ViewLayoutFloating` |
| Layout > Windows Outside the Main Window |  | `DetachedWindows` |
| Camera View | **Ctrl+Shift+C** | `ToggleCamera` |
| XY (Top) View |  | `ToggleView` |
| XZ (Front) View |  | `ToggleFrontView` |
| YZ (Side) View |  | `ToggleSideView` |
| Model Browser | **/** | `ToggleModelBrowser` |
| Entity Browser |  | `ToggleEntityBrowser` |
| Entity Inspector | **N** | `ToggleEntityInspector` |
| Layers Browser | **L** | `ToggleLayersBrowser` |
| Shapes |  | `ToggleShapes` |
| Surface Inspector | **S** | `SurfaceInspector` |
| UV Editor |  | `ToggleUVEditor` |
| Entity List | **Shift+L** | `ToggleEntityList` |
| Problems |  | `ToggleProblemList` |
| Camera > Focus on Selected | **Tab** | `CameraFocusOnSelected` |
| Camera > Center | **End** | `CenterView` |
| Camera > Up Floor | **PgUp** | `UpFloor` |
| Camera > Down Floor | **PgDown** | `DownFloor` |
| Camera > Far Clip Plane In | **Ctrl+[** | `CubicClipZoomIn` |
| Camera > Far Clip Plane Out | **Ctrl+]** | `CubicClipZoomOut` |
| Camera > Next leak spot | **Ctrl+Shift+K** | `NextLeakSpot` |
| Camera > Previous leak spot | **Ctrl+Shift+L** | `PrevLeakSpot` |
| Orthographic > Next (XY, XZ, YZ) | **Ctrl+Tab** | `NextView` |
| Orthographic > XY (Top) | **Num+7** | `ViewTop` |
| Orthographic > XZ (Front) | **Num+1** | `ViewFront` |
| Orthographic > YZ (Side) | **Num+3** | `ViewSide` |
| Orthographic > Focus on Selected | **`** | `XYFocusOnSelected` |
| Orthographic > Center on Selected | **Ctrl+Shift+Tab** | `CenterXYView` |
| Orthographic > XY 100% |  | `Zoom100` |
| Orthographic > XY Zoom In |  | `ZoomIn` |
| Orthographic > XY Zoom Out | **Insert** | `ZoomOut` |
| Show > Show Entity Angles |  | `ShowAngles` |
| Show > Show Entity Names |  | `ShowNames` |
| Show > Show Light Radiuses |  | `ShowLightRadiuses` |
| Show > Show Entity Boxes |  | `ShowBboxes` |
| Show > Show Entities as Models |  | `ShowEntityModels` |
| Show > Show See-through Entity Boxes |  | `ShowSeeThroughBoxes` |
| Show > Show Entity Connections |  | `ShowConnections` |
| Show > Show 2D Size Info | **J** | `ShowSize2d` |
| Show > Show 3D Size Info |  | `ShowSize3d` |
| Show > Show Crosshair | **Shift+X** | `ToggleCrosshairs` |
| Show > Show Grid | **0** | `ToggleGrid` |
| Show > Show Mouse Hints |  | `ShowMouseHints` |
| Show > Show Grid on 3D Faces |  | `ShowFaceGrid` |
| Show > Show 3D Outlines |  | `ShowOutlines` |
| Show > Fade Distant 3D Outlines |  | `FadeOutlines` |
| Show > Solid 3D Selection Outlines |  | `SolidSelectionOutlines` |
| Show > Show Blocks |  | `ShowBlocks` |
| Show > Show Coordinates |  | `ShowCoordinates` |
| Show > Show Window Outline |  | `ShowWindowOutline` |
| Show > Show Axes |  | `ShowAxes` |
| Show > Show 2D Workzone |  | `ShowWorkzone2d` |
| Show > Show 3D Workzone |  | `ShowWorkzone3d` |
| Show > Show Renderer Stats |  | `ShowStats` |
| Hide Selected | **H** | `HideSelected` |
| Isolate Selected | **Alt+H** | `IsolateSelected` |
| Show Hidden | **Shift+H** | `ShowHidden` |
| Region > Off |  | `RegionOff` |
| Region > Set XY |  | `RegionSetXY` |
| Region > Set Brush |  | `RegionSetBrush` |
| Region > Set Selection | **Ctrl+Shift+R** | `RegionSetSelection` |

## Modify menu

| Menu item | Keys | Command |
|---|---|---|
| Components > Edges | **E** | `DragEdges` |
| Components > Vertices | **V** | `DragVertices` |
| Components > Faces | **F** | `DragFaces` |
| Snap To Grid | **Ctrl+G** | `SnapToGrid` |
| Nudge > Nudge Left | **Alt+Left** | `SelectNudgeLeft` |
| Nudge > Nudge Right | **Alt+Right** | `SelectNudgeRight` |
| Nudge > Nudge Up | **Alt+Up** | `SelectNudgeUp` |
| Nudge > Nudge Down | **Alt+Down** | `SelectNudgeDown` |
| Nudge > Nudge +Z | **Num++** | `MoveSelectionUP` |
| Nudge > Nudge -Z | **Num+-** | `MoveSelectionDOWN` |
| Rotate > Rotate X |  | `RotateSelectionX` |
| Rotate > Rotate Y |  | `RotateSelectionY` |
| Rotate > Rotate Z |  | `RotateSelectionZ` |
| Rotate > Rotate Clockwise |  | `RotateSelectionClockwise` |
| Rotate > Rotate Anticlockwise |  | `RotateSelectionAnticlockwise` |
| Flip > Flip X |  | `MirrorSelectionX` |
| Flip > Flip Y |  | `MirrorSelectionY` |
| Flip > Flip Z |  | `MirrorSelectionZ` |
| Flip > Flip Horizontally |  | `MirrorSelectionHorizontally` |
| Flip > Flip Vertically |  | `MirrorSelectionVertically` |
| Arbitrary rotation... | **Shift+R** | `ArbitraryRotation` |
| Arbitrary scale... | **Ctrl+Shift+S** | `ArbitraryScale` |
| Repeat > Repeat Transforms | **Ctrl+R** | `RepeatTransforms` |
| Repeat > Reset Transforms | **Alt+R** | `ResetTransforms` |

## Build menu

| Menu item | Keys | Command |
|---|---|---|
| Customize... |  | `BuildMenuCustomize` |
| Run recent build | **F5** | `Build_runRecentExecutedBuild` |

## Grid menu

| Menu item | Keys | Command |
|---|---|---|
| Grid0.125 |  | `SetGrid0.125` |
| Grid0.25 |  | `SetGrid0.25` |
| Grid0.5 |  | `SetGrid0.5` |
| Grid1 | **1** | `SetGrid1` |
| Grid2 | **2** | `SetGrid2` |
| Grid4 | **3** | `SetGrid4` |
| Grid8 | **4** | `SetGrid8` |
| Grid16 | **5** | `SetGrid16` |
| Grid32 | **6** | `SetGrid32` |
| Grid64 | **7** | `SetGrid64` |
| Grid128 | **8** | `SetGrid128` |
| Grid256 | **9** | `SetGrid256` |
| Grid512 |  | `SetGrid512` |
| Grid1024 |  | `SetGrid1024` |

## Misc menu

| Menu item | Keys | Command |
|---|---|---|
| Theming > OpenGL Font... |  | `OpenGLFont` |
| Find Entity/Brush... |  | `FindBrush` |
| Map Info... | **M** | `MapInfo` |
| Refresh models |  | `RefreshReferences` |
| Fullscreen | **F11** | `Fullscreen` |
| Maximize view | **F12** | `MaximizeView` |
| Maximize view, keep panels | **Alt+W** | `MaximizeViewInViews` |

## Entity menu

| Menu item | Keys | Command |
|---|---|---|
| Connect Entities | **Ctrl+K** | `EntitiesConnect` |
| Move Primitives to Entity | **Ctrl+M** | `EntityMovePrimitivesToLast` |
| Select Color... | **K** | `EntityColorSet` |
| Normalize Color |  | `EntityColorNormalize` |
| Reload Entity Definitions |  | `EntityReloadDefinitions` |

## Brush menu

| Menu item | Keys | Command |
|---|---|---|
| Prism... |  | `BrushPrism` |
| Cone... |  | `BrushCone` |
| Sphere... |  | `BrushSphere` |
| Rock... |  | `BrushRock` |
| Icosahedron... |  | `BrushIcosahedron` |
| CSG > CSG Subtract | **Shift+U** | `CSGSubtract` |
| CSG > CSG Merge |  | `CSGMerge` |
| CSG > CSG Wrap Merge | **Ctrl+U** | `CSGWrapMerge` |
| CSG > CSG Intersect | **Ctrl+Shift+U** | `CSGIntersect` |
| CSG > Make Room |  | `CSGroom` |
| CSG > CSG Tool |  | `CSGTool` |
| Clipper > Clip selection | **Return** | `ClipperClip` |
| Clipper > Split selection | **Shift+Return** | `ClipperSplit` |
| Clipper > Flip Clip orientation | **Ctrl+Return** | `ClipperFlip` |
| Make detail | **Alt+D** | `MakeDetail` |
| Make structural | **Alt+S** | `MakeStructural` |
| Texture Lock | **Shift+T** | `TogTexLock` |
| Texture Vertex Lock |  | `TogTexVertexLock` |
| Reset Texture | **Shift+N** | `TextureReset/Cap` |
| AutoCaulk Selected | **F4** | `AutoCaulkSelected` |
| Draw Shape > Box |  | `DrawShapeBox` |
| Draw Shape > Stairs |  | `DrawShapeStairs` |
| Draw Shape > Arch |  | `DrawShapeArch` |
| Draw Shape > Cylinder |  | `DrawShapeCylinder` |
| Draw Shape > Hollow Cylinder |  | `DrawShapeHollowCylinder` |
| Sweep Faces... |  | `ToggleSweep` |
| Terrain > Make Terrain... |  | `TerrainCreate` |
| Terrain > Make Terrain from Ground... |  | `TerrainFromGround` |
| Terrain > Terrain Settings... |  | `TerrainSettings` |
| Terrain > Sculpt and Paint Terrain... |  | `ToggleSculpt` |
| Terrain > Import Height Picture... |  | `TerrainImport` |
| Terrain > Export Height Picture... |  | `TerrainExport` |

## Curve menu

| Menu item | Keys | Command |
|---|---|---|
| Simple Patch Mesh... | **Shift+P** | `SimplePatchMesh` |
| Bevel |  | `PatchBevel` |
| End cap |  | `PatchEndCap` |
| Cylinder (9x3) |  | `PatchCylinder` |
| Square Cylinder (9x3) |  | `PatchSquareCylinder` |
| Exact Cylinder... |  | `PatchXactCylinder` |
| Cone (9x3) |  | `PatchCone` |
| Exact Cone... |  | `PatchXactCone` |
| Sphere (9x5) |  | `PatchSphere` |
| Exact Sphere... |  | `PatchXactSphere` |
| Cap Selection | **Shift+C** | `CapCurrentCurve` |
| Insert/Delete > Insert (2) First Columns | **Ctrl+Shift+Num++** | `PatchInsertFirstColumn` |
| Insert/Delete > Insert (2) Last Columns |  | `PatchInsertLastColumn` |
| Insert/Delete > Insert (2) First Rows | **Ctrl+Num++** | `PatchInsertFirstRow` |
| Insert/Delete > Insert (2) Last Rows |  | `PatchInsertLastRow` |
| Insert/Delete > Del First (2) Columns |  | `PatchDeleteFirstColumn` |
| Insert/Delete > Del Last (2) Columns | **Ctrl+Shift+Num+-** | `PatchDeleteLastColumn` |
| Insert/Delete > Del First (2) Rows |  | `PatchDeleteFirstRow` |
| Insert/Delete > Del Last (2) Rows | **Ctrl+Num+-** | `PatchDeleteLastRow` |
| Matrix > Invert | **Ctrl+I** | `InvertCurve` |
| Matrix > Transpose | **Ctrl+Shift+M** | `MatrixTranspose` |
| Matrix > Re-disperse Rows |  | `RedisperseRows` |
| Matrix > Re-disperse Columns |  | `RedisperseCols` |
| Matrix > Smooth Rows | **Ctrl+W** | `SmoothRows` |
| Matrix > Smooth Columns | **Ctrl+Shift+W** | `SmoothCols` |
| Texture > Reset Texture | **Shift+N** | `TextureReset/Cap` |
| Texture > Naturalize | **Ctrl+N** | `NaturalizePatch` |
| Texture > Invert X | **Ctrl+Shift+I** | `InvertCurveTextureX` |
| Texture > Invert Y | **Shift+I** | `InvertCurveTextureY` |
| Deform... |  | `PatchDeform` |
| Thicken... | **Ctrl+T** | `PatchThicken` |

## Help menu

| Menu item | Keys | Command |
|---|---|---|
| Manual | **F1** | `OpenManual` |
| Check for NetRadiant update |  | `CheckForUpdate` |

## Textures panel

| Menu item | Keys | Command |
|---|---|---|
| View > Hide Unused | **U** | `ShowInUse` |
| View > Show All | **Ctrl+A** | `ShowAllTextures` |
| View > Show Shaders |  | `ToggleShowShaders` |
| View > Show Textures |  | `ToggleShowTextures` |
| View > ShaderList Only |  | `ToggleShowShaderlistOnly` |
| View > Hide Image Missing |  | `FilterNotex` |
| View > Fixed Size |  | `FixedSize` |
| View > Transparency |  | `EnableAlpha` |
| View > Tags GUI |  | `TagsToggleGui` |
| Tags > Add tag |  | `TagAdd` |
| Tags > Rename tag |  | `TagRename` |
| Tags > Delete tag |  | `TagDelete` |
| Tags > Copy tags from selected |  | `TagCopy` |
| Tags > Paste tags to selected |  | `TagPaste` |
| Tags > Search tag |  | `TagSearch` |
| Tags > Search Untagged |  | `TagSearchUntagged` |

## In no menu

Buttons, camera keys and second keys of other commands.

| Name | Keys | Command |
|---|---|---|
| Brush3 Sided | **Ctrl+3** | `Brush3Sided` |
| Brush4 Sided | **Ctrl+4** | `Brush4Sided` |
| Brush5 Sided | **Ctrl+5** | `Brush5Sided` |
| Brush6 Sided | **Ctrl+6** | `Brush6Sided` |
| Brush7 Sided | **Ctrl+7** | `Brush7Sided` |
| Brush8 Sided | **Ctrl+8** | `Brush8Sided` |
| Brush9 Sided | **Ctrl+9** | `Brush9Sided` |
| Camera Angle Down |  | `CameraAngleDown` |
| Camera Angle Up |  | `CameraAngleUp` |
| Camera Back | **Down** | `CameraBack` |
| Camera Down |  | `CameraDown` |
| Camera Forward | **Up** | `CameraForward` |
| Camera Free Focus | **Tab** | `CameraFreeFocus` |
| Camera Free Move Back | **S** | `CameraFreeMoveBack` |
| Camera Free Move Back2 | **Down** | `CameraFreeMoveBack2` |
| Camera Free Move Down |  | `CameraFreeMoveDown` |
| Camera Free Move Forward | **W** | `CameraFreeMoveForward` |
| Camera Free Move Forward2 | **Up** | `CameraFreeMoveForward2` |
| Camera Free Move Left | **A** | `CameraFreeMoveLeft` |
| Camera Free Move Left2 | **Left** | `CameraFreeMoveLeft2` |
| Camera Free Move Right | **D** | `CameraFreeMoveRight` |
| Camera Free Move Right2 | **Right** | `CameraFreeMoveRight2` |
| Camera Free Move Up |  | `CameraFreeMoveUp` |
| Camera Left | **Left** | `CameraLeft` |
| Camera Mode Next | **Shift+]** | `CameraModeNext` |
| Camera Mode Prev | **Shift+[** | `CameraModePrev` |
| Camera Right | **Right** | `CameraRight` |
| Camera Speed Dec | **Shift+Num+-** | `CameraSpeedDec` |
| Camera Speed Inc | **Shift+Num++** | `CameraSpeedInc` |
| Camera Strafe Left | **A** | `CameraStrafeLeft` |
| Camera Strafe Right | **D** | `CameraStrafeRight` |
| Camera Up |  | `CameraUp` |
| Delete Selection2 | **Backspace** | `DeleteSelection2` |
| Delete Selection3 | **Delete** | `DeleteSelection3` |
| Entity Move Primitives To First |  | `EntityMovePrimitivesToFirst` |
| Entity Ungroup |  | `EntityUngroup` |
| Entity Ungroup Primitives |  | `EntityUngroupPrimitives` |
| Find Replace Textures |  | `FindReplaceTextures` |
| Fit Texture | **Ctrl+F** | `FitTexture` |
| Fit Texture Height |  | `FitTextureHeight` |
| Fit Texture Height Only |  | `FitTextureHeightOnly` |
| Fit Texture Width |  | `FitTextureWidth` |
| Fit Texture Width Only |  | `FitTextureWidthOnly` |
| Grid Down | **[** | `GridDown` |
| Grid Up | **]** | `GridUp` |
| Layers Menu | **Shift+Q** | `LayersMenu` |
| Mouse Build | **B** | `MouseBuild` |
| Mouse Drag |  | `MouseDrag` |
| Mouse Drag Or Transform | **Q** | `MouseDragOrTransform` |
| Mouse Rotate | **R** | `MouseRotate` |
| Mouse Rotate Or Scale |  | `MouseRotateOrScale` |
| Mouse Scale |  | `MouseScale` |
| Mouse Transform |  | `MouseTransform` |
| Mouse Translate | **W** | `MouseTranslate` |
| Mouse UV | **G** | `MouseUV` |
| Redo2 | **Ctrl+Y** | `Redo2` |
| Refresh Shaders |  | `RefreshShaders` |
| Search From Start |  | `SearchFromStart` |
| Tex Rotate Clock | **Shift+PgDown** | `TexRotateClock` |
| Tex Rotate Counter | **Shift+PgUp** | `TexRotateCounter` |
| Tex Scale Down | **Ctrl+Down** | `TexScaleDown` |
| Tex Scale Left | **Ctrl+Left** | `TexScaleLeft` |
| Tex Scale Right | **Ctrl+Right** | `TexScaleRight` |
| Tex Scale Up | **Ctrl+Up** | `TexScaleUp` |
| Tex Shift Down | **Shift+Down** | `TexShiftDown` |
| Tex Shift Left | **Shift+Left** | `TexShiftLeft` |
| Tex Shift Right | **Shift+Right** | `TexShiftRight` |
| Tex Shift Up | **Shift+Up** | `TexShiftUp` |
| Texture Project Axial |  | `TextureProjectAxial` |
| Texture Project Cam |  | `TextureProjectCam` |
| Texture Project Ortho |  | `TextureProjectOrtho` |
| Toggle Clipper | **X** | `ToggleClipper` |
| Toggle Console | **O** | `ToggleConsole` |
| Toggle Cubic Clip | **Ctrl+\** | `ToggleCubicClip` |
| Toggle Grid Snap |  | `ToggleGridSnap` |
| Toggle Textures | **T** | `ToggleTextures` |
| Un Select Selection2 | **Escape** | `UnSelectSelection2` |
