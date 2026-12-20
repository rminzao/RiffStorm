using System;
using System.IO;
using System.Text;
using UnityEngine;
using RiffStorm.Stage;

namespace RiffStorm.Bridge
{
    // Local Windows integration fixture. Production builds inject a calibrated
    // IStageSource instead. The native engine is the only place deciding hits.
    internal sealed class AsfaltoSource : IStageSource, IDisposable
    {
        internal readonly NativeSession Session;
        readonly AudioSource voice;
        readonly bool automatic;
        readonly int fixedMs;
        readonly int[] releaseTimes = new int[5];
        int cursor;
        int previous = -1;
        bool finished;
        bool heardSamples;
        double lastProgress;

        public AsfaltoSource(GameObject host, bool auto, int frozen)
        {
            string root = Path.GetDirectoryName(Application.dataPath);
            automatic = auto;
            fixedMs = frozen;

            var clip = ReadPcm(Path.Combine(root, "Asfalto.wav"));
            voice = host.AddComponent<AudioSource>();
            voice.clip = clip;
            voice.playOnAwake = false;
            voice.mute = auto;
            Application.runInBackground = true;
            Session = new NativeSession(File.ReadAllText(Path.Combine(root, "dificil.json")));
            Debug.Log($"STAGE_NATIVE_OK notes={Session.Result.Length} rate={clip.frequency}");
            if (fixedMs < 0)
            {
                lastProgress = Time.realtimeSinceStartupAsDouble;
                voice.Play();
            }
        }

        static AudioClip ReadPcm(string path)
        {
            using var reader = new BinaryReader(File.OpenRead(path), Encoding.ASCII);
            string Label() => Encoding.ASCII.GetString(reader.ReadBytes(4));
            if (Label() != "RIFF")
                throw new InvalidDataException("Esperava áudio RIFF");
            reader.ReadUInt32();
            if (Label() != "WAVE")
                throw new InvalidDataException("Esperava WAVE");
            var stream = reader.BaseStream;
            bool pcm = false;
            while (stream.Position + 8 <= stream.Length)
            {
                var type = Label();
                uint size = reader.ReadUInt32();
                long start = stream.Position;
                if (start + size > stream.Length)
                    break;
                if (type == "fmt " && size >= 16)
                {
                    pcm = reader.ReadUInt16() == 1 && reader.ReadUInt16() == 2 && reader.ReadInt32() == 44100;
                    stream.Position = start + 14;
                    pcm &= reader.ReadUInt16() == 16;
                }
                if (type == "data" && pcm && size > 0 && size % 4 == 0 && size <= 44100 * 4 * 180)
                {
                    var bytes = reader.ReadBytes((int)size);
                    var samples = new float[bytes.Length / 2];
                    for (int i = 0; i < samples.Length; i++)
                        samples[i] = (short)(bytes[i*2] | bytes[i*2+1] << 8) / 32768f;

                    var clip = AudioClip.Create("Asfalto", samples.Length / 2, 2, 44100, false);
                    if (clip.SetData(samples, 0))
                        return clip;
                    break;
                }
                stream.Position = start + size + size % 2;
            }
            throw new InvalidDataException("Asfalto.wav precisa ser PCM estéreo, 16 bits, 44,1 kHz");
        }

        public bool TryRead(out StageFrame frame)
        {
            int ms = fixedMs >= 0 ? fixedMs :
                (int)(voice.timeSamples * 1000L / voice.clip.frequency);
            if (fixedMs < 0 && ms > previous)
            {
                lastProgress = Time.realtimeSinceStartupAsDouble;
                if (!heardSamples && ms > 0)
                {
                    heardSamples = true;
                    Debug.Log($"STAGE_AUDIO_OK position={voice.timeSamples} rate={voice.clip.frequency} frames={voice.clip.samples} channels={voice.clip.channels}");
                }
            }
            if (fixedMs < 0 && Time.realtimeSinceStartupAsDouble - lastProgress > 10)
                throw new InvalidOperationException("A reprodução de áudio não avançou em 10 segundos");
            bool ended = fixedMs < 0 && !voice.isPlaying && previous > 0;
            if (ended)
                ms = (int)(voice.clip.samples * 1000L / voice.clip.frequency);
            ms = Math.Max(ms, previous);
            if (automatic || fixedMs >= 0)
            {
                // Keep input timestamps intact even when rendering stalls.
                while (previous < ms)
                {
                    int tick = Math.Min(ms, previous + 8);
                    Session.Step(tick, AutoMask(tick));
                    previous = tick;
                }
            }
            else
            {
                int keys = (Input.GetKey(KeyCode.A) ? 1 : 0) | (Input.GetKey(KeyCode.S) ? 2 : 0)
                    | (Input.GetKey(KeyCode.D) ? 4 : 0) | (Input.GetKey(KeyCode.F) ? 8 : 0)
                    | (Input.GetKey(KeyCode.G) ? 16 : 0);
                Session.Step(ms, keys);
                previous = ms;
            }
            if (ended && !finished)
            {
                finished = true;
                Debug.Log($"STAGE_END hits={Session.Hits}/{Session.Result.Length} combo={Session.Combo} score={Session.Score}");
                bool success = !automatic || (Session.Combo == Session.Result.Length && Session.Score > 0);
                Application.Quit(success ? 0 : 7);
            }
            float beat = ms * (144f / 60000f);
            frame = new StageFrame(ms, beat, .75f, false, beat >= 104 && beat < 136);
            return true;
        }

        int AutoMask(int ms)
        {
            int[] notes = Session.Triples;
            while (cursor < notes.Length && notes[cursor] <= ms)
            {
                releaseTimes[notes[cursor + 1]] = notes[cursor] + Mathf.Max(notes[cursor + 2], 55);
                cursor += 3;
            }
            int levels = 0;
            for (int i = 0; i < 5; i++)
                if (releaseTimes[i] > ms)
                    levels |= 1 << i;
            return levels;
        }

        public void Dispose()
        {
            Session.Dispose();
            if (voice != null && voice.clip != null)
            {
                voice.Stop();
                UnityEngine.Object.Destroy(voice.clip);
            }
        }
    }
}
