# Step 5: menu rows without an icon

Rows of the top bar's and the 3D view's menus that keep an empty space where other rows have an icon, because no icon was a good match. Mani can say which ones should still get one.

Collected from the menus' code. Names that Blender makes up while running are not in it: checkbox rows, entries from add-ons and assets, recent files, and the undo history. These have no icon of their own either, unless Blender or the add-on gives them one.

Step 6 gave every row of these menus an icon, and of the menus they open: File, Edit, View, Select, Add, Object, Mesh, Vertex, Edge, Face, Sculpt, Mask and Face Sets. `test_menu_row_icons_ios.py` checks that in every mode. Checkbox rows keep their checkbox. Rows of the user's own assets, and of add-ons that don't come with Blender, have none unless they bring one.

`Close` is only without an icon for Grease Pencil strokes. In File > Project it has one.

199 rows are left, in other menus or a level deeper:

- **A**: Active Layer; Add (with Targets); Add IK to Bone; Adjust Area Light Size; Adjust Area Light X Size; Adjust Area Light Y Size; Adjust Empty Display Size; Adjust Extrusion; Adjust Focal Length; Adjust Focus Distance; Adjust Light Power; Adjust Light Radius; Adjust Offset; Adjust Spot Light Beam Angle; Adjust Spot Light Blend; Adjust Sun Light Angle; Align to Active Bone or Parent; Apply Pose as Rest Pose; Apply Selected as Rest Pose; Apply Visual Transform to Pose; Arrange; Assign Automatic from Bones; Assign Custom Property Values as Default; Assign from Bone Envelopes; Auto-Name Front/Back; Auto-Name Left/Right; Auto-Name Top/Bottom
- **B**: Blend Pose with Rest Pose; Blend to Neighbor; Bone Roll; Bone Settings; Bridge Faces; Brightness/Contrast
- **C**: Calculate; Camera Lens Scale; Circle •; Clean Up Operator Presets; Clear Motion Paths; Clear Pose Constraints; Clear Roll; Clear Tilt; Clear Transform; Clear User Transforms; Close; Control Points; Convert to Mesh Plane; Convert to Particle System; Copy Constraints to Selected Bones; Copyright ©; Corner Angle; Custom Normal
- **D**: DOF Distance (Pick); Debug Menu; Decimate Curve; Decrease Kerning; Degree °; Delete Active Keyframe (Active Layer); Delete Active Keyframe (All Layers); Delete Active Keyframes (All Layers); Delete Duplicate Frames; Delete Other Workspaces; Dirty Vertex Colors; Dissolve Bones; Dissolve Selected Bone(s); Draw; Duplicate Active Keyframe (Active Layer); Duplicate Active Keyframe (All Layers)
- **E**: Edit Metadata; Edit Preview Image; Edit Workspace; Euro €; Extrude to Cursor
- **F**: Face Area; Fill Between Joints; Flip (Distortion Free); Flip Quaternions; Florin ƒ
- **G**: German Eszett ß; Gradient (Linear); Gradient (Radial); Guillemet «; Guillemet »
- **H**: Hue/Saturation/Value
- **I**: Increase Kerning; Insert Blank Keyframe (Active Layer); Insert Blank Keyframe (All Layers); Interpolate Sequence; Inverse Kinematics; Inverted Exclamation Mark ¡; Inverted Question Mark ¿
- **J**: Join Fills
- **K**: Kerning
- **L**: Lock Only Selected; Lock Only Unselected; Lock Unselected; Look at Surface
- **M**: Make Regular; Materials; Medium; Memory Statistics; Move to Layer; Multiplication ×
- **N**: New Face from Edges; Next Character
- **O**: Object & Data; Object & Data & Materials; Object Animation; Object Data Animation; On Selected Keyframes; On Selected Markers; Only Fills; Only Strokes; Outline
- **P**: Paint; Paste by Layer; Per Mille ‰; Point; Pose Breakdowner; Pound £; Previous Character; Project from View; Project from View (Bounds); Propagate; Push Pose from Breakdown
- **R**: Recalculate Handles; Recalculate Roll; Redraw Timer; Registered Trademark ®; Rekey; Relax Pose to Breakdown; Remove Doubles; Remove Fill Guides; Render; Reproject Strokes; Reset Kerning; Reset UVs; Reset Unkeyed; Reset Vertex Color; Reveal Selected; Revert to Asset
- **S**: Sample Group; Sample Weight; Save Changes to Asset; Save Screenshot (Editor); Scale BBone; Scale Envelope Distance; Segments; Select; Select Roots; Select Tips; Separate Fills; Set Active Material; Set Caps; Set Color Attribute; Set Corner Type; Set Curve Radius; Set Curve Resolution; Set Goal Weight; Set Handle Type; Set Resolution; Set Roll; Set Spline Type; Set Start Point; Set Stroke Type; Set Uniform Opacity; Set Uniform Thickness; Set Weight; Set as Active Material; Simplify; Simplify Stroke; Smooth Curve Radius; Smooth Curve Tilt; Smooth Curve Weight; Smooth Laplacian; Smooth Vertex Colors; Snap Vertices; Snap to Deformed Surface; Snap to Nearest Surface; Special Characters; Splash Screen; Strong; Superscript ²; Superscript ³; Superscript ¹
- **T**: To Last Keyframe (Make Cyclic); To Lowercase; To Next Keyframe; To Uppercase; Toggle Cyclic; Trace Image to Grease Pencil; Transfer Weights
- **U**: Unify Length; Unlock Unselected; Update All Motion Paths; Update Armature Motion Paths
- **V**: Vertex Color from Weight
- **W**: Weak; Weight Set
- **Y**: Yen ¥
