// A gameplay system placing a spectator camera by hand: flagged.
#include <cy/servers/camera/server.h>

void spectate(cy::camera::CameraServer& cameras, cy::camera::RigHandle rig, cy::Transform pose) {
    (void)cameras.override_pose(rig, pose);
}
