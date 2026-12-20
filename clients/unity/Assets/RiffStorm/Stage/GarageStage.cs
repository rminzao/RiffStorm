using System;
using System.Collections;
using System.IO;
using UnityEngine;
using UnityEngine.Rendering;
using RiffStorm.Bridge;

namespace RiffStorm.Stage
{
    public sealed class GarageStage : MonoBehaviour
    {
        static readonly int Concert = Shader.PropertyToID("_Concert");
        Camera lens;
        Material surface;
        Material beams;
        GarageBand band;
        AsfaltoSource demo;
        IStageSource source;
        StageFrame frame;
        Highway highway;
        int frozen = -1;
        bool capture;

        // Called by a host before Start. Source lifetime remains with the host.
        public void Bind(IStageSource external)
        {
            if (demo != null)
                throw new InvalidOperationException("O modo de teste já tem uma fonte de áudio");
            source = external ?? throw new ArgumentNullException(nameof(external));
        }

        static Material StageMaterial(string asset)
        {
            var shader = Resources.Load<Shader>(asset);
            if (!shader || !shader.isSupported)
                throw new InvalidOperationException("Shader indisponível " + asset);
            return new Material(shader);
        }

        void Start()
        {
            try
            {
                var cameraObject = new GameObject("Câmera de palco");
                cameraObject.transform.SetParent(transform, false);
                lens = cameraObject.AddComponent<Camera>();
                lens.clearFlags = CameraClearFlags.SolidColor;
                lens.backgroundColor = Color.black;
                lens.nearClipPlane = .05f;
                lens.farClipPlane = 50;
                lens.allowHDR = false;
                surface = StageMaterial("Palco");
                beams = StageMaterial("Fachos");
                var set = new Geometry();
                var fx = new Geometry();
                Backline.Build(set, fx);
                band = new GarageBand(set, transform, surface);
                set.Bake(transform, surface, "Garagem");
                fx.Bake(transform, beams, "Iluminação");
                if (source == null)
                {
                    cameraObject.AddComponent<AudioListener>();
                    SetupPreview();
                }
            }
            catch (Exception e) { Fail(e); }
        }

        void SetupPreview()
        {
            var args = Environment.GetCommandLineArgs();
            string Value(string name, string fallback)
            {
                int index = Array.IndexOf(args,name);
                if (index < 0)
                    return fallback;
                if (index+1 >= args.Length)
                    throw new ArgumentException(name);
                return args[index+1];
            }
            string path = Value("--capture", null);
            capture = path != null;
            if (capture && (!int.TryParse(Value("--time-ms", "6200"), out frozen) ||
                            frozen < 0 || frozen > 900000))
                throw new ArgumentException("--time-ms");
            bool automatic = Array.IndexOf(args, "--auto") >= 0;
            if (automatic || Array.IndexOf(args, "--demo") >= 0)
            {
                demo = new AsfaltoSource(gameObject, automatic, frozen);
                source = demo;
                highway = new Highway(transform, StageMaterial("Pista"), demo.Session);
            }
            if (capture)
                StartCoroutine(SaveFrame(path));
        }

        void Update()
        {
            try
            {
                if (source == null)
                {
                    // A visual rehearsal only. Never drives input or judgment.
                    int ms = capture ? frozen : (int)(Time.timeSinceLevelLoadAsDouble * 1000);
                    float beat = ms * (144f / 60000f);
                    frame = new StageFrame(ms, beat, .86f, beat % 128 >= 112, beat % 128 >= 96);
                }
                else if (!source.TryRead(out frame))
                    return;
                float pulse = Mathf.Exp(-6 * Mathf.Repeat(frame.Beat,1));
                Shader.SetGlobalVector(Concert, new Vector4(frame.Beat, pulse, frame.Power ? 1 : 0, frame.Intensity));
                band.Pose(frame);
                StageCamera.Pose(lens, frame, highway != null);
                highway?.Draw(frame.SongMs);
            }
            catch (Exception e) { Fail(e); }
        }

        void Fail(Exception error)
        {
            Debug.LogException(error);
            enabled = false;
            StopAllCoroutines();
            Application.Quit(3);
        }


        RenderTexture output;
        int rendered;
        bool ready;

        void FrameRendered(ScriptableRenderContext context, Camera current)
        {
            if (ready && current == lens && current.targetTexture == output)
                ++rendered;
        }

        IEnumerator SaveFrame(string path)
        {
            Application.runInBackground = true;
            double deadline = Time.realtimeSinceStartupAsDouble + 30;
            while (!SplashScreen.isFinished)
            {
                if (Time.realtimeSinceStartupAsDouble >= deadline)
                {
                    Fail(new TimeoutException("A abertura do player não terminou"));
                    yield break;
                }
                yield return null;
            }

            output = new RenderTexture(Screen.width, Screen.height, 24, RenderTextureFormat.ARGB32);
            if (!output.Create())
            {
                Fail(new InvalidOperationException("Não foi possível preparar a textura de captura"));
                yield break;
            }
            lens.targetTexture = output;
            RenderPipelineManager.endCameraRendering += FrameRendered;
            yield return null;
            ready = true;
            var request = new RenderPipeline.StandardRequest { destination = output };
            int attempts = 0;
            while (rendered < 3)
            {
                if (Time.realtimeSinceStartupAsDouble >= deadline)
                {
                    Fail(new TimeoutException("A URP não concluiu três quadros de palco"));
                    yield break;
                }
                // Hidden windows can skip presentation entirely. Ask URP for
                // explicit off-screen frames when its normal loop is suspended.
                if (++attempts > 5)
                {
                    try { RenderPipeline.SubmitRenderRequest(lens, request); }
                    catch (Exception e) { Fail(e); yield break; }
                }
                yield return null;
            }

            var previous = RenderTexture.active;
            Texture2D image = null;
            try
            {
                RenderTexture.active = output;
                image = new Texture2D(output.width, output.height, TextureFormat.RGB24, false);
                image.ReadPixels(new Rect(0,0,output.width,output.height),0,0,false);
                var pixels = image.GetPixels32();
                int lit = 0, dark = 0;
                foreach (var pixel in pixels)
                {
                    int luma = pixel.r + pixel.g*2 + pixel.b;
                    if (luma > 240) ++lit;
                    if (luma < 160) ++dark;
                }
                if (lit < pixels.Length/50 || dark < pixels.Length/50)
                    throw new InvalidDataException("Captura sem contraste de palco. Imagem rejeitada.");
                var full = Path.GetFullPath(path);
                Directory.CreateDirectory(Path.GetDirectoryName(full));
                File.WriteAllBytes(full, image.EncodeToPNG());
                Debug.Log($"STAGE_CAPTURE_OK {frame.SongMs} ms {output.width}x{output.height} frames={rendered} lit={lit}");
                Application.Quit(0);
            }
            catch (Exception e) { Fail(e); }
            finally
            {
                RenderTexture.active = previous;
                if (image) Destroy(image);
                ReleaseTarget();
            }
        }

        void ReleaseTarget()
        {
            RenderPipelineManager.endCameraRendering -= FrameRendered;
            ready = false;
            if (lens) lens.targetTexture = null;
            if (output)
            {
                output.Release();
                Destroy(output);
                output = null;
            }
        }

        void OnDestroy()
        {
            ReleaseTarget();
            demo?.Dispose();
            highway?.Dispose();
            foreach (var filter in GetComponentsInChildren<MeshFilter>())
                Destroy(filter.sharedMesh);
            if (surface) Destroy(surface);
            if (beams) Destroy(beams);
        }
    }
}
