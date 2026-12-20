using System;
using System.Runtime.InteropServices;

namespace RiffStorm.Stage
{
    // One immutable snapshot per render. Song time already includes the user's
    // calibration. Neither note judgment nor clock advancement belongs here.
    [StructLayout(LayoutKind.Sequential, Pack = 4)]
    public readonly struct StageFrame
    {
        public readonly int SongMs;
        public readonly float Beat;
        public readonly float Intensity;
        public readonly int Flags;

        public bool Power => (Flags & 1) != 0;
        public bool Solo => (Flags & 2) != 0;

        public StageFrame(int songMs, float beat, float intensity, bool power, bool solo)
        {
            SongMs = songMs;
            Beat = beat;
            Intensity = Math.Clamp(intensity, 0f, 1f);
            Flags = (power ? 1 : 0) | (solo ? 2 : 0);
        }
    }

    public interface IStageSource
    {
        bool TryRead(out StageFrame frame);
    }
}
