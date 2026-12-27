"use client";

import { useCallback, useEffect, useRef, useState } from "react";
import { GAP_MS, type Note } from "@/lib/melody";

/** Toca notas con onda cuadrada, parecida al buzzer. Solo suena una melodía a la vez. */
let stopCurrent: (() => void) | undefined;

export function usePlayer() {
  const [playing, setPlaying] = useState(false);
  const mine = useRef<(() => void) | undefined>(undefined);

  const stop = useCallback(() => mine.current?.(), []);
  const play = useCallback((notes: Note[]) => {
    stopCurrent?.();
    const audio = new AudioContext();
    const oscillator = audio.createOscillator();
    const volume = audio.createGain();
    oscillator.type = "square";
    volume.gain.value = 0;
    oscillator.connect(volume).connect(audio.destination);
    let at = audio.currentTime + 0.05;
    for (const { hz, ms } of notes) {
      if (hz) {
        oscillator.frequency.setValueAtTime(hz, at);
        volume.gain.setValueAtTime(0.06, at);
        volume.gain.setValueAtTime(0, at + (ms - GAP_MS) / 1000);
      }
      at += ms / 1000;
    }
    let done = false;
    const end = () => {
      if (done) return;
      done = true;
      if (stopCurrent === end) stopCurrent = undefined;
      setPlaying(false);
      void audio.close();
    };
    oscillator.onended = end;
    oscillator.start();
    oscillator.stop(at);
    stopCurrent = mine.current = end;
    setPlaying(true);
  }, []);

  useEffect(() => () => mine.current?.(), []);
  return { play, stop, playing };
}
