// Shared by preview_template.html and sequence_template.html (inlined by the build scripts).
const RandomBetween = (Low, High) => Low + Math.random() * (High - Low);
const Normalize = V => { const L = Math.hypot(...V) || 1; return V.map(C => C / L); };
const Cross = (P, Q) => [P[1]*Q[2]-P[2]*Q[1], P[2]*Q[0]-P[0]*Q[2], P[0]*Q[1]-P[1]*Q[0]];

function DirectionInCone(Axis, AngleDegrees) {
  // Unreal treats the value as the full cone angle.
  const Forward = Normalize(Axis);
  const Side = Normalize(Cross(Forward, Math.abs(Forward[2]) < 0.9 ? [0, 0, 1] : [1, 0, 0]));
  const Up = Cross(Side, Forward);
  const Tilt = Math.acos(RandomBetween(Math.cos(AngleDegrees * Math.PI / 360), 1));
  const Spin = Math.random() * Math.PI * 2;
  return Forward.map((C, Axis3) => C * Math.cos(Tilt) + (Side[Axis3] * Math.cos(Spin) + Up[Axis3] * Math.sin(Spin)) * Math.sin(Tilt));
}

function MakeParticle(Emitter, Origin) {
  let Offset = [0, 0, 0];
  if (Emitter.sphereRadius) {
    const Distance = Emitter.sphereRadius * Math.cbrt(Math.random());
    Offset = DirectionInCone([0, 0, 1], 360).map(C => C * Distance);
  }
  const Speed = RandomBetween(...Emitter.speed);
  const SizeMix = Math.random();
  return {
    Emitter, Age: 0, Life: RandomBetween(...Emitter.lifetime),
    Position: Origin.map((C, Axis3) => C + Offset[Axis3]),
    Velocity: DirectionInCone(Emitter.coneAxis, Emitter.coneAngle).map(C => C * Speed),
    Size: [0, 1].map(Axis2 => Emitter.spriteSize[0][Axis2] + SizeMix * (Emitter.spriteSize[1][Axis2] - Emitter.spriteSize[0][Axis2])),
    Spin: Math.random() * Math.PI * 2
  };
}

// Moves every particle and returns the ones still alive.
function AdvanceParticles(List, DeltaTime) {
  for (const Particle of List) {
    const { gravity, drag } = Particle.Emitter;
    const Damping = Math.exp(-drag * DeltaTime);
    Particle.Velocity = Particle.Velocity.map((C, Axis3) => C * Damping + gravity[Axis3] * DeltaTime);
    Particle.Position = Particle.Position.map((C, Axis3) => C + Particle.Velocity[Axis3] * DeltaTime);
    Particle.Age += DeltaTime;
  }
  return List.filter(Particle => Particle.Age < Particle.Life);
}

function ProjectPoint([X, Y, Z], Camera, Canvas) {
  const CosYaw = Math.cos(Camera.yaw), SinYaw = Math.sin(Camera.yaw);
  const CosPitch = Math.cos(Camera.pitch), SinPitch = Math.sin(Camera.pitch);
  const Right = -X * SinYaw + Y * CosYaw;
  const Planar = X * CosYaw + Y * SinYaw;
  const Depth = Camera.distance - (Planar * CosPitch + Z * SinPitch);
  const Up = -Planar * SinPitch + Z * CosPitch;
  const Scale = Canvas.height * 0.9 / Math.max(Depth, 1);
  return { x: Canvas.width / 2 + Right * Scale, y: Canvas.height / 2 - Up * Scale, Scale, Depth };
}

function DrawParticle(Context, Particle, Point, Project) {
  const Emitter = Particle.Emitter;
  const Alpha = Math.min(1, Emitter.color[3] * (1 - Particle.Age / Particle.Life));
  // Rough stand-in for tone mapping: bright HDR values bleed towards white.
  const Peak = Math.max(...Emitter.color.slice(0, 3), 1e-3);
  const Glow = Peak > 1 ? 1 - Math.exp(-Peak / 12) : 0;
  const Channels = Emitter.color.slice(0, 3).map(C => Math.round(255 * Math.min(1, Math.pow(C / Math.max(Peak, 1), 0.45) * (1 - Glow * 0.3) + Glow * 0.3)));
  Context.globalCompositeOperation = Peak > 1 ? "lighter" : "source-over";
  let Angle = Particle.Spin;
  if (Emitter.template === "DirectionalBurst") {
    const Ahead = Project(Particle.Position.map((C, Axis3) => C + Particle.Velocity[Axis3] * 0.01));
    Angle = Math.atan2(Ahead.y - Point.y, Ahead.x - Point.x) - Math.PI / 2;
  }
  Context.save();
  Context.translate(Point.x, Point.y); Context.rotate(Angle);
  Context.scale(Math.max(Particle.Size[0] * Point.Scale / 2, 0.5), Math.max(Particle.Size[1] * Point.Scale / 2, 0.5));
  const Gradient = Context.createRadialGradient(0, 0, 0, 0, 0, 1);
  Gradient.addColorStop(0, `rgba(${Channels},${Alpha})`);
  Gradient.addColorStop(1, `rgba(${Channels},0)`);
  Context.fillStyle = Gradient; Context.fillRect(-1, -1, 2, 2);
  Context.restore();
  Context.globalCompositeOperation = "source-over";
}

// ---- Grey box tank (specs with preview.tank) ----
// Boxes as [min, max] in cm, pivot on the ground: hull, turret, barrel. 220 x 160 x 100 overall.
const TankBoxes = [
  { Low: [-110, -80, 0], High: [110, 80, 60], Shade: 128 },
  { Low: [-60, -48, 60], High: [40, 48, 100], Shade: 150 },
  { Low: [40, -9, 71], High: [160, 9, 89], Shade: 112 }
];
const Easing = {
  linear: T => T,
  easeIn: T => T * T,
  easeOut: T => 1 - (1 - T) * (1 - T),
  easeInOut: T => T < 0.5 ? 2 * T * T : 1 - 2 * (1 - T) * (1 - T)
};

// Keys are [time, scaleXY, scaleZ, easing of the segment that ends on this key].
function TankScaleAt(Keys, Time) {
  if (Time <= Keys[0][0]) return [Keys[0][1], Keys[0][2]];
  for (let Index = 1; Index < Keys.length; Index++) {
    const [End, EndXY, EndZ, Ease] = Keys[Index], [Start, StartXY, StartZ] = Keys[Index - 1];
    if (Time <= End) {
      const Mix = Easing[Ease || "linear"]((Time - Start) / Math.max(End - Start, 1e-6));
      return [StartXY + (EndXY - StartXY) * Mix, StartZ + (EndZ - StartZ) * Mix];
    }
  }
  const Last = Keys[Keys.length - 1];
  return [Last[1], Last[2]];
}

// World space has the effect origin at zero, so the ground is at -OriginHeight.
function ScaledTank([ScaleXY, ScaleZ], OriginHeight) {
  if (ScaleXY <= 0.001 || ScaleZ <= 0.001) return [];
  return TankBoxes.map(({ Low, High, Shade }) => ({
    Low: [Low[0] * ScaleXY, Low[1] * ScaleXY, Low[2] * ScaleZ - OriginHeight],
    High: [High[0] * ScaleXY, High[1] * ScaleXY, High[2] * ScaleZ - OriginHeight],
    Shade
  }));
}

// True when the tank is between the point and the camera, or the point is inside it.
function HiddenByTank(Position, CameraPosition, Boxes) {
  const Ray = CameraPosition.map((C, Axis3) => C - Position[Axis3]);
  return Boxes.some(({ Low, High }) => {
    let Enter = 0, Leave = 1;
    for (let Axis3 = 0; Axis3 < 3; Axis3++) {
      const Direction = Ray[Axis3] || 1e-9;
      const First = (Low[Axis3] - Position[Axis3]) / Direction, Second = (High[Axis3] - Position[Axis3]) / Direction;
      Enter = Math.max(Enter, Math.min(First, Second)); Leave = Math.min(Leave, Math.max(First, Second));
    }
    return Enter <= Leave;
  });
}

function DrawTankBoxes(Context, Boxes, CameraPosition, Project) {
  const Faces = [];
  for (const Box of Boxes) {
    for (let Axis3 = 0; Axis3 < 3; Axis3++) {
      for (const [Side, Value] of [[-1, Box.Low[Axis3]], [1, Box.High[Axis3]]]) {
        if ((CameraPosition[Axis3] - Value) * Side <= 0) continue;
        const [U, V] = [0, 1, 2].filter(Other => Other !== Axis3);
        const Corners = [[Box.Low[U], Box.Low[V]], [Box.High[U], Box.Low[V]], [Box.High[U], Box.High[V]], [Box.Low[U], Box.High[V]]]
          .map(([First, Second]) => { const Corner = [0, 0, 0]; Corner[Axis3] = Value; Corner[U] = First; Corner[V] = Second; return Project(Corner); });
        const Light = Axis3 === 2 ? 1.1 : Axis3 === 0 ? 0.82 : 0.66;
        Faces.push({ Corners, Shade: Math.round(Box.Shade * Light), Depth: Corners.reduce((Sum, C) => Sum + C.Depth, 0) / 4 });
      }
    }
  }
  Faces.sort((L, R) => R.Depth - L.Depth);
  for (const { Corners, Shade } of Faces) {
    Context.beginPath();
    Corners.forEach((Corner, Index) => Index ? Context.lineTo(Corner.x, Corner.y) : Context.moveTo(Corner.x, Corner.y));
    Context.closePath();
    Context.fillStyle = `rgb(${Shade},${Shade},${Shade + 4})`; Context.fill();
    Context.strokeStyle = "#3a3c40"; Context.lineWidth = 1; Context.stroke();
  }
}

const CameraPositionOf = Camera => [Math.cos(Camera.pitch) * Math.cos(Camera.yaw), Math.cos(Camera.pitch) * Math.sin(Camera.yaw), Math.sin(Camera.pitch)].map(C => C * Camera.distance);

// Ground, then what the tank hides, then the tank, then the rest. Sprites below the ground are not drawn.
function DrawTankScene(Context, Canvas, Camera, Particles, Scale, OriginHeight) {
  const Project = Point => ProjectPoint(Point, Camera, Canvas);
  Context.globalCompositeOperation = "source-over";
  Context.fillStyle = "#B08A60"; Context.fillRect(0, 0, Canvas.width, Canvas.height);
  Context.strokeStyle = "#a27f58"; Context.lineWidth = 1;
  for (let Line = -600; Line <= 600; Line += 100) {
    for (const [Start, End] of [[[Line, -600, -OriginHeight], [Line, 600, -OriginHeight]], [[-600, Line, -OriginHeight], [600, Line, -OriginHeight]]]) {
      const P = Project(Start), Q = Project(End);
      if (P.Depth < 5 || Q.Depth < 5) continue;
      Context.beginPath(); Context.moveTo(P.x, P.y); Context.lineTo(Q.x, Q.y); Context.stroke();
    }
  }
  const Boxes = ScaledTank(Scale, OriginHeight), CameraPosition = CameraPositionOf(Camera);
  const Sorted = Particles.filter(Particle => Particle.Position[2] >= -OriginHeight)
    .map(Particle => ({ Particle, Point: Project(Particle.Position), bHidden: HiddenByTank(Particle.Position, CameraPosition, Boxes) }))
    .filter(E => E.Point.Depth > 5).sort((L, R) => R.Point.Depth - L.Point.Depth);
  for (const E of Sorted) if (E.bHidden) DrawParticle(Context, E.Particle, E.Point, Project);
  DrawTankBoxes(Context, Boxes, CameraPosition, Project);
  for (const E of Sorted) if (!E.bHidden) DrawParticle(Context, E.Particle, E.Point, Project);
}
