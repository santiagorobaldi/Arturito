"""Analiza ensayos al escalon y superpone velocidad [rad/s] y esfuerzo [% PWM]."""

import csv
from pathlib import Path
import sys
import matplotlib.pyplot as plt
import numpy as np


def resolver_rutas(args: list[str]) -> tuple[Path, Path | None]:
    """Resuelve (ruta_principal, ruta_pwm_opcional) desde argumentos o ensayos_csv/."""
    if len(args) >= 2:
        return Path(args[0]), Path(args[1])

    if len(args) == 1:
        ruta = Path(args[0])
        if ruta.name.endswith("_vel.csv"):
            par_pwm = ruta.with_name(ruta.name.replace("_vel.csv", "_pwm.csv"))
            return ruta, (par_pwm if par_pwm.exists() else None)
        if ruta.name.endswith("_pwm.csv"):
            par_vel = ruta.with_name(ruta.name.replace("_pwm.csv", "_vel.csv"))
            if par_vel.exists():
                return par_vel, ruta
        return ruta, None

    carpeta = Path("ensayos_csv")
    archivos_vel = sorted(carpeta.glob("escalon_*_vel.csv"))
    if archivos_vel:
        ruta_vel = archivos_vel[-1]
        par_pwm = ruta_vel.with_name(ruta_vel.name.replace("_vel.csv", "_pwm.csv"))
        return ruta_vel, (par_pwm if par_pwm.exists() else None)

    archivos = sorted(carpeta.glob("escalon_*.csv"))
    if not archivos:
        raise FileNotFoundError(
            "No se encontraron archivos en 'ensayos_csv/'. Pasá la ruta por argumento."
        )
    return archivos[-1], None


def cargar_datos_vel(ruta_csv: Path):
    t_us, entrada, w_izq, w_der = [], [], [], []
    with open(ruta_csv, "r", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        columnas = [c.strip() for c in (reader.fieldnames or [])]

        if "pwm" in columnas:
            modo = "lazo_abierto"
            col_entrada = "pwm"
        elif "w_ref" in columnas:
            modo = "lazo_cerrado"
            col_entrada = "w_ref"
        else:
            raise KeyError(
                f"Encabezado inesperado {columnas}. Se esperaba 'pwm' o 'w_ref'."
            )

        for row in reader:
            t_us.append(float(row["t_us"]))
            entrada.append(float(row[col_entrada]))
            w_izq.append(float(row["w_izq"]))
            w_der.append(float(row["w_der"]))

    return (
        modo,
        np.array(t_us) / 1000.0,  # [ms]
        np.array(entrada),
        np.array(w_izq),
        np.array(w_der),
    )


def cargar_datos_pwm(ruta_csv: Path):
    t_us, pwm_izq, pwm_der = [], [], []
    with open(ruta_csv, "r", encoding="utf-8") as f:
        reader = csv.DictReader(f)
        columnas = [c.strip() for c in (reader.fieldnames or [])]
        if "pwm_izq" not in columnas or "pwm_der" not in columnas:
            raise KeyError(
                f"Encabezado inesperado {columnas} en {ruta_csv}. Se esperaba 'pwm_izq,pwm_der'."
            )
        for row in reader:
            t_us.append(float(row["t_us"]))
            pwm_izq.append(float(row["pwm_izq"]))
            pwm_der.append(float(row["pwm_der"]))

    return np.array(t_us) / 1000.0, np.array(pwm_izq), np.array(pwm_der)


def analizar_respuesta(
    t_ms: np.ndarray,
    w: np.ndarray,
    val_escalon: float,
    modo: str,
    pwm: np.ndarray | None = None,
):
    # Promediar el último 30% de la captura como régimen permanente
    idx_regimen = int(len(w) * 0.70)
    t_regimen_ms = float(t_ms[idx_regimen])
    w_final = float(np.mean(w[idx_regimen:]))

    # Objetivo del 63.2% del valor final alcanzado
    w_63 = 0.632 * w_final
    signo = 1.0 if w_final >= 0 else -1.0
    cruces = np.where((signo * w) >= (signo * w_63))[0]

    if len(cruces) > 0 and cruces[0] > 0:
        idx = int(cruces[0])
        t0, t1 = t_ms[idx - 1], t_ms[idx]
        w0, w1 = w[idx - 1], w[idx]
        tau_ms = t0 + (w_63 - w0) * (t1 - t0) / (w1 - w0)
    else:
        tau_ms = float(t_ms[cruces[0]]) if len(cruces) > 0 else 0.0

    # Sobrepico respecto al valor de régimen
    w_pico = float(np.max(signo * w)) * signo
    sobrepico_pct = (
        max(0.0, (abs(w_pico) - abs(w_final)) / abs(w_final) * 100.0)
        if abs(w_final) > 1e-6
        else 0.0
    )

    res = {
        "w_final": w_final,
        "w_63": w_63,
        "tau_ms": tau_ms,
        "tau_s": tau_ms / 1000.0,
        "t_regimen_ms": t_regimen_ms,
        "sobrepico_pct": sobrepico_pct,
    }

    if modo == "lazo_abierto":
        res["K"] = w_final / val_escalon
    else:
        res["w_ref"] = val_escalon
        res["error_ss"] = val_escalon - w_final
        if pwm is not None and len(pwm) > 0:
            pwm_ss = float(np.mean(pwm[int(len(pwm) * 0.70) :]))
            res["pwm_ss"] = pwm_ss
            res["pwm_pico"] = float(np.max(np.abs(pwm)))
            res["K_carga"] = (w_final / pwm_ss) if abs(pwm_ss) > 1e-6 else 0.0

    return res


def graficar_motor(
    ax,
    t_ms,
    w,
    entrada,
    res,
    titulo,
    color_vel,
    modo,
    t_ms_pwm=None,
    pwm=None,
    color_pwm="#d95f02",
):
    ax.plot(t_ms, w, label="Velocidad medida [rad/s]", color=color_vel, linewidth=1.9, zorder=4)

    if modo == "lazo_cerrado":
        ax.plot(
            t_ms,
            entrada,
            color="black",
            linestyle="--",
            linewidth=1.3,
            label=f"Referencia = {res['w_ref']:.2f} rad/s",
            zorder=3,
        )
        ax.axhline(
            res["w_final"],
            color="dimgray",
            linestyle="-.",
            linewidth=1.1,
            label=f"ω_ss = {res['w_final']:.2f} rad/s (err = {res['error_ss']:+.2f} rad/s)",
        )
        texto_caja = (
            f"τ_lc = {res['tau_ms']:.1f} ms\n"
            f"ω_ss = {res['w_final']:.2f} rad/s\n"
            f"Sobrepico = {res['sobrepico_pct']:.1f}%"
        )
        if "pwm_ss" in res:
            texto_caja += f"\nPWM_ss = {res['pwm_ss']:.1f}% (K_piso = {res['K_carga']:.3f})"
    else:
        if res["tau_ms"] > 0:
            w_modelo = res["K"] * np.max(np.abs(entrada)) * (1.0 - np.exp(-t_ms / res["tau_ms"]))
            ax.plot(
                t_ms,
                w_modelo,
                color="dimgray",
                linestyle="--",
                linewidth=1.3,
                label="Modelo 1er orden ajustado",
            )
        ax.axhline(
            res["w_final"],
            color="black",
            linestyle="-.",
            linewidth=1.1,
            label=f"ω_ss = {res['w_final']:.2f} rad/s → K = {res['K']:.4f}",
        )
        texto_caja = f"τ_la = {res['tau_ms']:.1f} ms\nK = {res['K']:.4f}"

    # Marcadores de Tau (63.2%)
    ax.axhline(
        res["w_63"],
        color="crimson",
        linestyle=":",
        linewidth=1.2,
        label=f"63.2% = {res['w_63']:.2f} rad/s (τ = {res['tau_ms']:.1f} ms)",
    )
    ax.axvline(res["tau_ms"], color="crimson", linestyle=":", linewidth=1.2)
    ax.plot(res["tau_ms"], res["w_63"], "ro", markersize=7, zorder=6)

    ax.annotate(
        texto_caja,
        xy=(res["tau_ms"], res["w_63"]),
        xytext=(res["tau_ms"] + t_ms[-1] * 0.05, res["w_63"] * 0.45),
        arrowprops=dict(arrowstyle="->", color="crimson", lw=1.2),
        fontsize=8.8,
        fontweight="bold",
        color="crimson",
        bbox=dict(boxstyle="round,pad=0.3", fc="white", ec="crimson", alpha=0.93),
        zorder=7,
    )

    ax.axhline(0.0, color="gray", linewidth=0.8)
    ax.set_title(titulo, fontweight="bold")
    ax.set_ylabel("Velocidad angular [rad/s]", color=color_vel, fontweight="bold")
    ax.tick_params(axis="y", labelcolor=color_vel)
    ax.grid(True, linestyle="--", alpha=0.35)

    # Eje secundario superpuesto para el esfuerzo de control (% PWM)
    if pwm is not None and t_ms_pwm is not None:
        w_min, w_max = ax.get_ylim()
        ax.set_ylim(min(-0.4, w_min), max(w_max * 1.08, 1.0))

        ax_pwm = ax.twinx()
        ax_pwm.plot(
            t_ms_pwm,
            pwm,
            color=color_pwm,
            linestyle="-",
            linewidth=1.45,
            alpha=0.82,
            label=f"PWM aplicado [%] (ss = {res.get('pwm_ss', 0.0):.1f}%)",
            zorder=2,
        )
        ax_pwm.set_ylabel("Ciclo de trabajo [% PWM]", color=color_pwm, fontweight="bold")
        ax_pwm.tick_params(axis="y", labelcolor=color_pwm)

        p_min = min(-4.0, float(np.min(pwm)) - 5.0)
        p_max = max(105.0, float(np.max(pwm)) + 5.0)
        ax_pwm.set_ylim(p_min, p_max)

        # Unificar leyenda de ambos ejes
        h1, l1 = ax.get_legend_handles_labels()
        h2, l2 = ax_pwm.get_legend_handles_labels()
        ax.legend(h1 + h2, l1 + l2, loc="lower right", fontsize=8.2, framealpha=0.93)
    else:
        ax.legend(loc="lower right", fontsize=8.5, framealpha=0.92)


def main():
    ruta_vel, ruta_pwm = resolver_rutas(sys.argv[1:])
    modo, t_ms, entrada, w_izq, w_der = cargar_datos_vel(ruta_vel)

    t_ms_pwm, pwm_izq, pwm_der = (None, None, None)
    if ruta_pwm is not None:
        t_ms_pwm, pwm_izq, pwm_der = cargar_datos_pwm(ruta_pwm)

    val_escalon = float(np.median(entrada[int(len(entrada) * 0.5) :]))
    res_izq = analizar_respuesta(t_ms, w_izq, val_escalon, modo, pwm_izq)
    res_der = analizar_respuesta(t_ms, w_der, val_escalon, modo, pwm_der)

    print(f"\nArchivo velocidad: {ruta_vel} [{modo.upper()}]")
    if ruta_pwm is not None:
        print(f"Archivo PWM:       {ruta_pwm}")

    if modo == "lazo_abierto":
        print(f"Escalón PWM: {val_escalon:.1f} %")
        print(f"IZQ -> K = {res_izq['K']:.4f}, tau_la = {res_izq['tau_ms']:.1f} ms")
        print(f"DER -> K = {res_der['K']:.4f}, tau_la = {res_der['tau_ms']:.1f} ms\n")
        subtitulo = f"Respuesta al Escalón Lazo Abierto ({val_escalon:.0f}% PWM)"
    else:
        print(f"Referencia: {val_escalon:.2f} rad/s")
        extra_izq = (
            f", PWM_ss = {res_izq['pwm_ss']:.1f}% (pico {res_izq['pwm_pico']:.1f}%, K_piso = {res_izq['K_carga']:.4f})"
            if "pwm_ss" in res_izq
            else ""
        )
        extra_der = (
            f", PWM_ss = {res_der['pwm_ss']:.1f}% (pico {res_der['pwm_pico']:.1f}%, K_piso = {res_der['K_carga']:.4f})"
            if "pwm_ss" in res_der
            else ""
        )
        print(
            f"IZQ -> w_ss = {res_izq['w_final']:.2f} rad/s, "
            f"tau_lc = {res_izq['tau_ms']:.1f} ms, sobrepico = {res_izq['sobrepico_pct']:.1f}%{extra_izq}"
        )
        print(
            f"DER -> w_ss = {res_der['w_final']:.2f} rad/s, "
            f"tau_lc = {res_der['tau_ms']:.1f} ms, sobrepico = {res_der['sobrepico_pct']:.1f}%{extra_der}\n"
        )
        subtitulo = f"Respuesta Lazo Cerrado PI (Ref = {val_escalon:.1f} rad/s)"

    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(11.5, 8.0), sharex=True)
    fig.suptitle(f"{subtitulo} - {ruta_vel.name}", fontsize=13, fontweight="bold")

    graficar_motor(
        ax1,
        t_ms,
        w_izq,
        entrada,
        res_izq,
        "Motor Izquierdo",
        "#1f77b4",
        modo,
        t_ms_pwm,
        pwm_izq,
        "#d95f02",
    )
    graficar_motor(
        ax2,
        t_ms,
        w_der,
        entrada,
        res_der,
        "Motor Derecho",
        "#2ca02c",
        modo,
        t_ms_pwm,
        pwm_der,
        "#7570b3",
    )
    ax2.set_xlabel("Tiempo [ms]")

    plt.tight_layout()
    plt.show()


if __name__ == "__main__":
    main()