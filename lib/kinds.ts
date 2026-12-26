/**
 * Alarmas y recordatorios son lo mismo en la base de datos y en el reloj.
 * En la web se separan: una alarma no tiene texto y un recordatorio sí.
 */
export type Kind = "alarma" | "recordatorio";

export const kindOf = (r: { text: string | null }): Kind => (r.text ? "recordatorio" : "alarma");

export const KINDS = {
  alarma: {
    path: "/alarmas", newPath: "/alarmas/nueva", title: "Alarmas", add: "Nueva", newTitle: "Nueva alarma",
    editTitle: "Editar alarma", delete: "Borrar alarma", confirm: "¿Borrar esta alarma?",
    empty: "Aún no hay alarmas. Crea una y el reloj sonará a esa hora.", past: "Ya sonó",
  },
  recordatorio: {
    path: "/recordatorios", newPath: "/recordatorios/nuevo", title: "Recordatorios", add: "Nuevo",
    newTitle: "Nuevo recordatorio", editTitle: "Editar recordatorio", delete: "Borrar recordatorio",
    confirm: "¿Borrar este recordatorio?",
    empty: "Aún no hay recordatorios. Crea uno y el reloj sonará y mostrará el texto.", past: "Ya sonó",
  },
} as const;
