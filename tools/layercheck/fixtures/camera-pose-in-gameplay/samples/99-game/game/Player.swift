// A game module writing the eye directly: flagged.
func show(_ camera: Camera, at eye: Vec3) throws {
    // The rig is bypassed.
    try camera.overridePose(Pose(position: eye))
    // camera-pose-waiver: a debug fly camera, reviewed.
    try camera.overridePose(Pose(position: eye))
}
