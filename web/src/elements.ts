// Palette metadata. Ids match grainfall::Element in the C++ engine.
export const enum El {
  Empty = 0, Wall, Sand, Water, Oil, Fire, Smoke, Steam, Lava, Stone, Ice, Snow,
  Plant, Wood, Acid, Gunpowder, Salt, Glass, Ember, Clone, Drain,
}

export const DESCRIPTIONS: Record<number, string> = {
  [El.Empty]: "Rubs things out. Dragging with the right mouse button erases too.",
  [El.Wall]: "Indestructible. Nothing gets through, not even acid.",
  [El.Sand]: "Piles into dunes and sinks in water. Lava melts it into glass.",
  [El.Water]: "Flows and levels out. Puts out fire and cools lava into stone.",
  [El.Oil]: "Lighter than water, so it floats. Burns long and hot.",
  [El.Fire]: "Flickers upwards. Lights wood, plants, oil and gunpowder.",
  [El.Smoke]: "Drifts up and fades away.",
  [El.Steam]: "Rises, then condenses back into water. Fogs up on ice.",
  [El.Lava]: "Slow molten rock. Sets things alight; water turns it into stone.",
  [El.Stone]: "Heavy rubble that drops straight down.",
  [El.Ice]: "Freezes the water it touches. Melts near heat or salt.",
  [El.Snow]: "Light, fluffy powder. Melts into water near heat.",
  [El.Plant]: "Grows into water. Very flammable.",
  [El.Wood]: "Solid fuel that burns slowly down to embers.",
  [El.Acid]: "Eats through almost anything, except glass and walls.",
  [El.Gunpowder]: "Explodes on contact with fire, and blasts chain through a pile.",
  [El.Salt]: "Dissolves in water and melts ice.",
  [El.Glass]: "Clear solid that acid cannot touch. Made by melting sand.",
  [El.Ember]: "Glowing coal that lights whatever it falls on.",
  [El.Clone]: "Copies the first element that touches it, forever.",
  [El.Drain]: "Swallows anything that falls into it.",
};

export const GROUPS: { title: string; ids: El[] }[] = [
  { title: "Powders", ids: [El.Sand, El.Snow, El.Salt, El.Gunpowder, El.Stone, El.Ember] },
  { title: "Liquids", ids: [El.Water, El.Oil, El.Lava, El.Acid] },
  { title: "Gases & fire", ids: [El.Fire, El.Smoke, El.Steam] },
  { title: "Solids", ids: [El.Wall, El.Wood, El.Plant, El.Ice, El.Glass] },
  { title: "Machines", ids: [El.Clone, El.Drain, El.Empty] },
];
