"use client";

import { Play, Square } from "lucide-react";
import { Button } from "@/components/ui/button";
import { unflatten } from "@/lib/melody";
import { usePlayer } from "./use-player";

export function PlayButton({ notes, name }: { notes: number[]; name: string }) {
  const { play, stop, playing } = usePlayer();
  const Icon = playing ? Square : Play;
  return (
    <Button type="button" variant="outline" className="size-12 shrink-0" aria-label={playing ? "Detener" : `Escuchar ${name}`}
      onClick={() => (playing ? stop() : play(unflatten(notes)))}>
      <Icon aria-hidden className="size-5" />
    </Button>
  );
}
