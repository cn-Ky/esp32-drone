// Drone bağlantısı: gerçek WebSocket veya tarayıcı içi simülasyon.
export interface Telemetry {
  roll: number;
  pitch: number;
  yawRate: number;
  armed: boolean;
  imu: boolean;
  motorsEnabled: boolean;
  vbat: number;
  lowBattery: boolean;
  motors: number[];
  fault: string;
}

export interface Link {
  send(message: string): void;
  close(): void;
}

interface Handlers {
  onTelemetry(t: Telemetry): void;
  onStatus(connected: boolean): void;
}

export function parseTelemetry(raw: string): Telemetry | null {
  try {
    const t = JSON.parse(raw);
    const numbers = [t.roll, t.pitch, t.yawRate, t.vbat];
    if (!numbers.every(Number.isFinite)) return null;
    if (typeof t.armed !== "boolean" || !Array.isArray(t.motors) || t.motors.length !== 4) return null;
    return t as Telemetry;
  } catch {
    return null;
  }
}

export function connectDrone(url: string, h: Handlers): Link {
  const ws = new WebSocket(url);
  ws.onopen = () => h.onStatus(true);
  ws.onclose = () => h.onStatus(false);
  ws.onmessage = (e) => {
    const t = parseTelemetry(String(e.data));
    if (t) h.onTelemetry(t);
  };
  return {
    send: (m) => {
      if (ws.readyState === WebSocket.OPEN) ws.send(m);
    },
    close: () => {
      ws.onopen = ws.onclose = ws.onmessage = null;
      ws.close();
    },
  };
}

/** Yalnızca arayüzü denemek içindir; fizik veya PID doğrulaması yapmaz. */
export function connectSimulator(h: Handlers): Link {
  let armed = false;
  let fault = "none";
  let [throttle, roll, pitch, yaw] = [0, 0, 0, 0];
  let simRoll = 0;
  let simPitch = 0;
  const timer = window.setInterval(() => {
    simRoll += (roll * 15 - simRoll) * 0.3;
    simPitch += (pitch * 15 - simPitch) * 0.3;
    const m = armed && throttle > 0.02 ? Math.min(throttle, 0.6) : 0;
    h.onTelemetry({
      roll: simRoll, pitch: simPitch, yawRate: yaw * 90, armed, imu: true,
      motorsEnabled: false, vbat: 0, lowBattery: false, motors: [m, m, m, m], fault,
    });
  }, 100);
  queueMicrotask(() => h.onStatus(true));
  return {
    send: (msg) => {
      if (msg === "ARM" && throttle <= 0.02) [armed, fault] = [true, "none"];
      if (msg === "DISARM") [armed, fault] = [false, "disarm"];
      if (msg === "KILL") [armed, fault, throttle] = [false, "kill", 0];
      if (msg.startsWith("C ")) [throttle, roll, pitch, yaw] = msg.slice(2).split(" ").map(Number);
    },
    close: () => {
      window.clearInterval(timer);
      h.onStatus(false);
    },
  };
}
