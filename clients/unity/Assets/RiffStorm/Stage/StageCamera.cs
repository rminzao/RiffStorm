using UnityEngine;
using static RiffStorm.Stage.Geometry;

namespace RiffStorm.Stage
{
    internal static class StageCamera
    {
        // Cuts on bar boundaries. During play the musicians stay at the sides
        // of the highway and camera parallax never moves a target.
        public static void Pose(Camera lens, StageFrame frame, bool playing)
        {
            float beat = Mathf.Max(0, frame.Beat);
            float sway = Mathf.Sin(beat * Mathf.PI / 16f);
            float rise = Mathf.Cos(beat * Mathf.PI / 16f);
            float zoom = Mathf.SmoothStep(0, 1, beat % 16 / 16);
            var position = V(.76f*sway, 1.70f+.18f*rise, -8.36f+.4f*zoom);
            var focus = V(.08f*sway,playing ? 1.47f : 1.69f,1.85f);
            float fov = 28.5f;
            if (!playing)
            {
                int shot = frame.Solo ? 1 : (int)(beat / 16) % 6;
                if (shot == 1 || shot == 4)
                {
                    int side = shot==1 ? -1 : 1;
                    position = V(side*(.53f+zoom),1.07f+zoom*.45f,-3.04f-zoom*.76f);
                    focus = V(2.14f*side,1.37f,0);
                    fov = 26;
                }
                else if (shot == 3)
                {
                    position = V(-.5f+1.05f*zoom,2.57f-.49f*zoom,-2.42f);
                    focus = V(0,1.62f,2.0f);
                }
                else if (shot == 5)
                    position = V(2.6f-5.2f*zoom,.74f+1.6f*zoom,-7.05f);
            }
            lens.transform.localPosition = position;
            lens.transform.localRotation = Quaternion.LookRotation(focus-position,Vector3.up);
            lens.fieldOfView = fov + Mathf.Clamp(1.78f-lens.aspect,0,1)*15;
        }
    }
}
