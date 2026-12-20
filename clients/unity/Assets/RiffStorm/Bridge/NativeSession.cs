using System;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;
using System.Collections.Generic;

namespace RiffStorm.Bridge
{
    internal sealed class NativeSession : IDisposable
    {
        const string Module = "RiffRhythm";

        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern IntPtr rs_create([In] int[] triples, int count, int level, int assist);
        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern void rs_destroy(IntPtr session);
        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern int rs_step(IntPtr session, int ms, int keyMask);
        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern int rs_score(IntPtr session);
        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern int rs_combo(IntPtr session);
        [DllImport(Module, CallingConvention = CallingConvention.Cdecl)]
        static extern int rs_state(IntPtr session, int note);

        IntPtr handle;
        public int Score { get; private set; }
        public int Combo { get; private set; }
        public int Hits { get; private set; }
        public int[] Triples { get; }
        public int[] Result { get; }
        public int Mask { get; private set; }
        public readonly int[] Flash = { -5000, -5000, -5000, -5000, -5000 };
        int unresolved;

        public NativeSession(string chart)
        {
            var values = new List<int>();
            var last = -1;
            foreach (Match entry in Regex.Matches(chart, @"\[\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\]"))
            {
                var ms = int.Parse(entry.Groups[1].Value);
                var lane = int.Parse(entry.Groups[2].Value);
                var hold = int.Parse(entry.Groups[3].Value);
                if (ms < last || lane > 4 || ms > 900000 || hold > 900000 - ms)
                    throw new FormatException("Nota inválida no mapa de demonstração");
                last = ms;
                values.Add(ms);
                values.Add(lane);
                values.Add(hold);
            }
            if (values.Count == 0 || values.Count > 150000)
                throw new FormatException("Mapa de demonstração inválido");
            Triples = values.ToArray();
            Result = new int[Triples.Length / 3];
            handle = rs_create(Triples, Result.Length, 2, 0);
            if (handle == IntPtr.Zero)
                throw new InvalidOperationException("Falha ao abrir o núcleo de ritmo");
        }

        public void Step(int ms, int mask)
        {
            if (handle == IntPtr.Zero)
                throw new ObjectDisposedException(nameof(NativeSession));

            Mask = mask;
            Hits = rs_step(handle, ms, mask);
            if (Hits < 0)
                throw new InvalidOperationException("Falha ao avançar o núcleo de ritmo");

            Score = rs_score(handle);
            Combo = rs_combo(handle);
            for (int i = unresolved; i < Result.Length && Triples[i*3] <= ms + 300; ++i)
            {
                if (Result[i] == 0)
                {
                    Result[i] = rs_state(handle, i);
                    if (Result[i] == 1)
                        Flash[Triples[i*3+1]] = ms;
                }
                if (i == unresolved && Result[i] != 0)
                    ++unresolved;
            }
        }

        public void Dispose()
        {
            if (handle == IntPtr.Zero)
                return;
            rs_destroy(handle);
            handle = IntPtr.Zero;
        }
    }
}
