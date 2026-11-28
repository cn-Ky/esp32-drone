import { useCallback, useEffect, useRef, useState } from "react";
import { connectDrone, connectSimulator, type Link, type Telemetry } from "./link";

const MAX_THROTTLE = 0.6;
const STICK = 0.5; // klavye komutu: tam açının yarısı

const FAULTS: Record<string, string> = {
  none: "Yok", kill: "Acil durdurma", link_lost: "Bağlantı koptu",
  imu_error: "Sensör hatası", tilt: "Aşırı eğim", disarm: "Disarm edildi",
};

export function App() {
  const [url, setUrl] = useState("ws://192.168.4.1:81");
  const [connected, setConnected] = useState(false);
  const [mode, setMode] = useState<"off" | "drone" | "sim">("off");
  const [t, setT] = useState<Telemetry | null>(null);
  const [stale, setStale] = useState(true);
  const [throttle, setThrottle] = useState(0);
  const [gains, setGains] = useState({ kp: "0.0012", ki: "0.0010", kd: "0.000015" });
  const link = useRef<Link | null>(null);
  const throttleRef = useRef(0);
  const keys = useRef(new Set<string>());
  const lastRx = useRef(0);
  const wasArmed = useRef(false);

  const applyThrottle = useCallback((v: number) => {
    const next = Math.min(MAX_THROTTLE, Math.max(0, v));
    throttleRef.current = next;
    setThrottle(next);
  }, []);

  const kill = useCallback(() => {
    applyThrottle(0);
    keys.current.clear();
    link.current?.send("KILL");
  }, [applyThrottle]);

  const disconnect = () => {
    kill();
    link.current?.close();
    link.current = null;
    setConnected(false);
    setMode("off");
    setT(null);
  };

  const connect = (next: "drone" | "sim") => {
    disconnect();
    const handlers = {
      onStatus: (ok: boolean) => {
        setConnected(ok);
        if (!ok) applyThrottle(0);
      },
      onTelemetry: (data: Telemetry) => {
        lastRx.current = Date.now();
        if (wasArmed.current && !data.armed) applyThrottle(0);
        wasArmed.current = data.armed;
        setT(data);
        setStale(false);
      },
    };
    try {
      link.current = next === "sim" ? connectSimulator(handlers) : connectDrone(url, handlers);
      setMode(next);
    } catch {
      alert("Geçersiz WebSocket adresi");
    }
  };

  // 20 Hz komut akışı. Kesilirse drone 300 ms içinde motorları kapatır.
  useEffect(() => {
    const id = window.setInterval(() => {
      const k = keys.current;
      const axis = (plus: string, minus: string) => (Number(k.has(plus)) - Number(k.has(minus))) * STICK;
      const roll = axis("d", "a");
      const pitch = axis("w", "s");
      const yaw = axis("q", "e");
      link.current?.send(`C ${throttleRef.current.toFixed(3)} ${roll} ${pitch} ${yaw}`);
      if (Date.now() - lastRx.current > 500) setStale(true);
    }, 50);
    return () => window.clearInterval(id);
  }, []);

  useEffect(() => {
    const down = (e: KeyboardEvent) => {
      if (e.code === "Space") {
        e.preventDefault();
        kill();
        return;
      }
      if (e.target instanceof HTMLInputElement) return;
      if (e.key === "ArrowUp" || e.key === "ArrowDown") {
        e.preventDefault();
        applyThrottle(throttleRef.current + (e.key === "ArrowUp" ? 0.02 : -0.02));
        return;
      }
      keys.current.add(e.key.toLowerCase());
    };
    const up = (e: KeyboardEvent) => {
      if (e.code === "Space") e.preventDefault(); // odaktaki butona basılmasın
      keys.current.delete(e.key.toLowerCase());
    };
    const hidden = () => document.hidden && kill();
    window.addEventListener("keydown", down);
    window.addEventListener("keyup", up);
    window.addEventListener("blur", kill);
    document.addEventListener("visibilitychange", hidden);
    return () => {
      window.removeEventListener("keydown", down);
      window.removeEventListener("keyup", up);
      window.removeEventListener("blur", kill);
      document.removeEventListener("visibilitychange", hidden);
    };
  }, [applyThrottle, kill]);

  useEffect(() => () => link.current?.close(), []);

  const live = connected && !stale && t !== null;
  const armed = live && t.armed;

  const sendGains = () => {
    const values = [gains.kp, gains.ki, gains.kd].map(Number);
    const limits = [0.02, 0.02, 0.001];
    if (values.every((v, i) => Number.isFinite(v) && v >= 0 && v <= limits[i]))
      link.current?.send(`G 0 ${values.join(" ")}`);
    else alert("Sınırlar: Kp ve Ki 0–0.02, Kd 0–0.001");
  };

  return (
    <main>
      <header>
        <h1>Drone Yer İstasyonu</h1>
        <span className={`badge ${armed ? "danger" : ""}`}>
          {!live ? "VERİ YOK" : armed ? "ARM EDİLDİ" : "DISARM"}
          {mode === "sim" && " · SİMÜLASYON"}
        </span>
      </header>

      <section className="row">
        <input aria-label="WebSocket adresi" value={url} onChange={(e) => setUrl(e.target.value)} />
        <button onClick={() => connect("drone")}>Bağlan</button>
        <button onClick={() => connect("sim")}>Simülasyon</button>
        <button onClick={disconnect} disabled={mode === "off"}>Kes</button>
      </section>

      <button className="kill" onMouseDown={kill} onClick={kill}>ACİL DURDUR (Boşluk)</button>

      <div className="grid">
        <section>
          <h2>Duruş</h2>
          <div className="horizon">
            <div className="ground" style={{ transform: `rotate(${live ? -t.roll : 0}deg) translateY(${live ? -t.pitch : 0}px)` }} />
            <div className="craft" />
          </div>
          <dl>
            <dt>Roll</dt><dd>{live ? `${t.roll.toFixed(1)}°` : "—"}</dd>
            <dt>Pitch</dt><dd>{live ? `${t.pitch.toFixed(1)}°` : "—"}</dd>
            <dt>Yaw hızı</dt><dd>{live ? `${t.yawRate.toFixed(0)}°/s` : "—"}</dd>
          </dl>
        </section>

        <section>
          <h2>Durum</h2>
          <dl>
            <dt>Sensör</dt><dd>{!live ? "—" : t.imu ? "Hazır" : "HATA"}</dd>
            <dt>Motor çıkışı</dt><dd>{!live ? "—" : t.motorsEnabled ? "Açık" : "Yazılımda kapalı"}</dd>
            <dt>Pil</dt><dd>{live && t.vbat > 0 ? `${t.vbat.toFixed(2)} V${t.lowBattery ? " DÜŞÜK, İNDİR" : ""}` : "Ölçülmüyor"}</dd>
            <dt>Son kapanma</dt><dd>{live ? FAULTS[t.fault] ?? t.fault : "—"}</dd>
          </dl>
          <div className="motors">
            {["M1 ön-sağ", "M2 arka-sağ", "M3 arka-sol", "M4 ön-sol"].map((name, i) => (
              <label key={name}>{name}<meter min={0} max={1} value={live ? t.motors[i] : 0} /></label>
            ))}
          </div>
        </section>

        <section>
          <h2>Kontrol</h2>
          <label>
            Gaz: %{Math.round(throttle * 100)}
            <input type="range" min={0} max={MAX_THROTTLE} step={0.01} value={throttle}
              onChange={(e) => applyThrottle(Number(e.target.value))} />
          </label>
          <div className="row">
            <button disabled={!live || armed || throttle > 0.02}
              onClick={(e) => { e.currentTarget.blur(); link.current?.send("ARM"); }}>Arm</button>
            <button disabled={!live} onClick={() => { applyThrottle(0); link.current?.send("DISARM"); }}>Disarm</button>
          </div>
          <p>↑ ↓ gaz · W S pitch · A D roll · Q E yaw · Boşluk acil durdur. Pencere odağı kaybolursa motorlar kapatılır.</p>
        </section>

        <section>
          <h2>Roll/Pitch hız PID</h2>
          {(["kp", "ki", "kd"] as const).map((k) => (
            <label key={k}>{k}
              <input inputMode="decimal" value={gains[k]} onChange={(e) => setGains({ ...gains, [k]: e.target.value })} />
            </label>
          ))}
          <button disabled={!live || armed || mode === "sim"} onClick={sendGains}>Gönder (yalnız disarm)</button>
        </section>
      </div>
    </main>
  );
}
