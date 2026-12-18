import os
import glob
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from scipy.optimize import curve_fit
from scipy.special import erfcx

# =====================================================================
# 1. USER & EXPERIMENTAL PARAMETERS (X-AXES ALREADY IN PICOSECONDS)
# =====================================================================
DATA_DIR = "data/10-12-2026"                    # Folder containing your .txt files
THICKNESS_MM = 0.510                # ~0.510 mm (510 um wafer) gives exact n_Si = 3.418!
CALIBRATE_THICKNESS_FROM_SI = False # Set True to auto-fit d from n_Si(1.0 THz) = 3.418

FREQ_MIN_THZ = 0.30
FREQ_MAX_THZ = 2.20
SKIP_FIRST_N_PTS = 2                # Drops the first-point stage turnaround spike in THz-TDS

# Physical constants
C_MM_PER_PS = 0.299792458
EPS_0 = 8.8541878128e-12            # F/m
Z_0 = 376.730313668                 # Free-space impedance (Ohms)
E_CHARGE = 1.602176634e-19          # C
N_SI_SUB = 3.418
EPS_INF = N_SI_SUB**2
# =====================================================================


def find_file(pattern):
    matches = sorted(glob.glob(os.path.join(DATA_DIR, pattern)))
    if not matches:
        matches = sorted(glob.glob(pattern))
    if not matches:
        raise FileNotFoundError(f"Could not find file matching: {pattern}")
    return matches[0]


def load_scan_df(filepath, skip_pts=SKIP_FIRST_N_PTS):
    df = pd.read_csv(filepath, header=None, sep=r"\s+")
    return df.iloc[skip_pts:].reset_index(drop=True)


def window_main_pulse(y, dt_ps, pre_ps=3.0, post_ps=8.0):
    """Isolates main THz pulse before the ~11.6 ps Fabry-Perot reflection."""
    n = len(y)
    peak_idx = np.argmax(np.abs(y))
    start = max(0, peak_idx - int(pre_ps / dt_ps))
    end = min(n, peak_idx + int(post_ps / dt_ps))

    win = np.zeros(n)
    taper = max(4, int(1.0 / dt_ps))
    r_end = min(end, start + taper)
    if r_end > start:
        win[start:r_end] = 0.5 * (1 - np.cos(np.pi * np.arange(r_end - start) / (r_end - start)))
    f_end = max(r_end, end - taper)
    win[r_end:f_end] = 1.0
    if end > f_end:
        win[f_end:end] = 0.5 * (1 + np.cos(np.pi * np.arange(end - f_end) / (end - f_end)))
    return y * win


def unwrap_from_anchor(wrapped_phase, freqs_thz, anchor_thz=1.00, fit_min=0.40, fit_max=1.60):
    anchor_idx = np.argmin(np.abs(freqs_thz - anchor_thz))
    unwrapped = np.empty_like(wrapped_phase)
    unwrapped[anchor_idx:] = np.unwrap(wrapped_phase[anchor_idx:])
    unwrapped[:anchor_idx + 1] = np.unwrap(wrapped_phase[:anchor_idx + 1][::-1])[::-1]

    fit_band = (freqs_thz >= fit_min) & (freqs_thz <= fit_max)
    _, intercept = np.polyfit(freqs_thz[fit_band], unwrapped[fit_band], 1)
    phase_offset = 2.0 * np.pi * np.round(intercept / (2.0 * np.pi))
    return -(unwrapped - phase_offset)


def convolved_exp_decay(t, amp, t0, sigma_irf, tau_rec, offset):
    """
    Overflow-free analytical convolution of a Gaussian (width sigma_irf)
    with a causal exponential decay (lifetime tau_rec) starting at t0.
    Evaluates erfcx(|z|) strictly at non-negative arguments so 0*inf never occurs.
    """
    t = np.asarray(t, dtype=float)
    dt = t - t0
    z = (sigma_irf / (np.sqrt(2.0) * tau_rec)) - (dt / (np.sqrt(2.0) * sigma_irf))

    out = np.empty_like(t)
    pos_z = z >= 0.0  # Pre-excitation / rising edge (t <= t0 + sigma^2/tau)

    # Branch 1: z >= 0 -> 0 < erfcx(z) <= 1, completely bounded
    if np.any(pos_z):
        g_pos = np.exp(-0.5 * (dt[pos_z] / sigma_irf) ** 2)
        out[pos_z] = 0.5 * amp * g_pos * erfcx(z[pos_z]) + offset

    # Branch 2: z < 0 -> use erfc(z) = 2 - erfc(-z) so erfcx(-z) is bounded in (0, 1]
    neg_z = ~pos_z
    if np.any(neg_z):
        exp_arg = np.clip(0.5 * (sigma_irf / tau_rec) ** 2 - (dt[neg_z] / tau_rec), -500.0, 500.0)
        g_neg = np.exp(-0.5 * (dt[neg_z] / sigma_irf) ** 2)
        out[neg_z] = amp * np.exp(exp_arg) - 0.5 * amp * g_neg * erfcx(-z[neg_z]) + offset

    return out


# =====================================================================
# PART 1: EQUILIBRIUM THz-TDS (Using high-SNR acc_5 matched scans)
# =====================================================================
f_ref_tds = find_file("*AutoScan_THzTDS*SamRot_138.0*acc_5*.txt")
f_sam_tds = find_file("*AutoScan_THzTDS*SamRot_178.0*acc_5*.txt")

df_ref = load_scan_df(f_ref_tds)
df_sam = load_scan_df(f_sam_tds)

t_min = max(df_ref[0].min(), df_sam[0].min())
t_max = min(df_ref[0].max(), df_sam[0].max())
dt_ps = np.mean(np.diff(df_ref[0]))
t_grid = np.arange(t_min, t_max + 0.5 * dt_ps, dt_ps)

y_ref = np.interp(t_grid, df_ref[0], df_ref[1])
y_sam = np.interp(t_grid, df_sam[0], df_sam[1])

y_ref -= np.mean(y_ref)
y_sam -= np.mean(y_sam)

if t_grid[np.argmax(np.abs(y_sam))] < t_grid[np.argmax(np.abs(y_ref))]:
    y_ref, y_sam = y_sam, y_ref

t_0_ref = t_grid[np.argmax(np.abs(y_ref))]
t_rel_tds = t_grid - t_0_ref
E0_peak_mV = np.max(np.abs(y_sam))

y_ref_win = window_main_pulse(y_ref, dt_ps, pre_ps=3.0, post_ps=8.0)
y_sam_win = window_main_pulse(y_sam, dt_ps, pre_ps=3.0, post_ps=8.0)

n_fft = 4 * (1 << (len(t_grid) - 1).bit_length())
freqs_thz = np.fft.rfftfreq(n_fft, d=dt_ps)
omega_rad_ps = 2.0 * np.pi * freqs_thz
omega_rad_s = omega_rad_ps * 1e12

E_ref = np.fft.rfft(y_ref_win, n=n_fft)
E_sam = np.fft.rfft(y_sam_win, n=n_fft)
H_tds = np.divide(E_sam, E_ref, out=np.zeros_like(E_sam), where=np.abs(E_ref) > 1e-12)

delta_phi = unwrap_from_anchor(np.angle(H_tds), freqs_thz)

if CALIBRATE_THICKNESS_FROM_SI:
    idx_cal = np.argmin(np.abs(freqs_thz - 1.00))
    THICKNESS_MM = (C_MM_PER_PS * delta_phi[idx_cal]) / (omega_rad_ps[idx_cal] * (N_SI_SUB - 1.0))

n_tds = np.zeros_like(freqs_thz)
kappa_tds = np.zeros_like(freqs_thz)
nz = freqs_thz > 0

n_tds[nz] = 1.0 + (C_MM_PER_PS * delta_phi[nz]) / (omega_rad_ps[nz] * THICKNESS_MM)
fresnel_tds = (4.0 * n_tds[nz]) / ((n_tds[nz] + 1.0) ** 2)
kappa_tds[nz] = -(C_MM_PER_PS / (omega_rad_ps[nz] * THICKNESS_MM)) * np.log(
    np.clip(np.abs(H_tds[nz]) / fresnel_tds, 1e-12, None)
)

eps1_tds = n_tds**2 - kappa_tds**2
eps2_tds = 2.0 * n_tds * kappa_tds
alpha_tds = (2.0 * omega_rad_ps * kappa_tds / C_MM_PER_PS) * 10.0
sigma1_tds = (EPS_0 * omega_rad_s * eps2_tds) * 1e-2
sigma2_tds = (EPS_0 * omega_rad_s * (EPS_INF - eps1_tds)) * 1e-2

valid = (freqs_thz >= FREQ_MIN_THZ) & (freqs_thz <= FREQ_MAX_THZ)

print("================ 1. EQUILIBRIUM THz-TDS RESULTS (ps AXIS) ================")
print(f"Time Step dt:             {dt_ps:.4f} ps (Nyquist = {freqs_thz[-1]:.2f} THz)")
print(f"Wafer Thickness d:        {THICKNESS_MM:.4f} mm")
print(f"Unpumped Si Peak E0:      {E0_peak_mV:.3f} mV")
print(f"Mean Refractive Index n:  {np.mean(n_tds[valid]):.4f}")
print(f"Mean Permittivity eps1:   {np.mean(eps1_tds[valid]):.4f}")
print(f"Mean Absorption alpha:    {np.mean(alpha_tds[valid]):.2f} cm^-1")
print(f"Equilibrium Conductivity: {np.mean(sigma1_tds[valid]):.5f} ± {np.std(sigma1_tds[valid]):.5f} S/cm\n")


# =====================================================================
# PART 2: 1D OPTP PUMP-PROBE DECAY & CARRIER TRANSPORT (FULL RANGE t < 0 & t >= 0)
# =====================================================================
optp_patterns = [
    ("FluRot 40.0° (acc 173)", 40.0, "Silicon_AutoScan_Optp*FluRot_40.0*.txt"),
    ("FluRot 43.0° (acc 152)", 43.0, "Silicon_AutoScan_Optp*FluRot_43.0*.txt"),
    ("FluRot 30.0° (acc 2)",   30.0, "test_AutoScan_Optp*FluRot_30.0*.txt"),
    ("FluRot 35.0° (acc 2)",   35.0, "test_AutoScan_Optp*FluRot_35.0*.txt"),
]

optp_results = []

print("================ 2. OPTP PUMP-PROBE DYNAMICS (FULL PRE- & POST-t0 FIT) ================")
for label, flurot_deg, pat in optp_patterns:
    try:
        fpath = find_file(pat)
    except FileNotFoundError:
        continue

    df_o = load_scan_df(fpath, skip_pts=0)
    t_pump_ps = df_o[0].to_numpy(dtype=float)
    de_o = df_o[1].to_numpy(dtype=float)

    n_pre = max(3, int(0.08 * len(de_o)))
    de_corr = de_o - np.mean(de_o[:n_pre])

    edge_idx = np.argmax(np.abs(np.diff(de_corr))) + 1
    t_rel_init = t_pump_ps - t_pump_ps[edge_idx]

    sign_pol = np.sign(de_corr[np.argmax(np.abs(de_corr))])
    y_abs_full = de_corr * sign_pol
    dt_step_o = np.median(np.abs(np.diff(t_rel_init)))
    span_o = np.max(t_rel_init) - np.min(t_rel_init)

    p0 = [
        np.max(y_abs_full),
        0.0,
        max(0.5, 1.5 * dt_step_o),
        max(50.0, 0.5 * span_o),
        0.0,
    ]
    bounds = (
        [0.0, -0.5 * span_o, 0.05, 1.0, -5.0],
        [200.0, 0.5 * span_o, 0.25 * span_o, 1e6, 5.0],
    )

    try:
        popt, pcov = curve_fit(convolved_exp_decay, t_rel_init, y_abs_full, p0=p0, bounds=bounds, maxfev=20000)
        amp_fit, t0_fit, sigma_irf_fit, tau_rec_ps, off_fit = popt
        perr = np.sqrt(np.diag(pcov))
        sigma_err_ps, tau_err_ps = perr[2], perr[3]

        t_rel_ps = t_rel_init - t0_fit
        t_dense = np.linspace(np.min(t_rel_ps), np.max(t_rel_ps), 600)
        y_fit_dense = sign_pol * convolved_exp_decay(t_dense + t0_fit, amp_fit, t0_fit, sigma_irf_fit, tau_rec_ps, off_fit)
        sigma_fit_dense = -((N_SI_SUB + 1.0) / Z_0) * (y_fit_dense / E0_peak_mV) * 1e3
    except RuntimeError:
        t_rel_ps = t_rel_init
        sigma_irf_fit, sigma_err_ps = np.nan, np.nan
        tau_rec_ps, tau_err_ps = np.nan, np.nan
        t_dense = t_rel_ps
        y_fit_dense = np.full_like(t_rel_ps, np.nan)
        sigma_fit_dense = np.full_like(t_rel_ps, np.nan)

    de_peak_mV = de_corr[np.argmax(np.abs(de_corr))]
    frac_dE = de_corr / E0_peak_mV
    d_sigma_sheet_S = -((N_SI_SUB + 1.0) / Z_0) * frac_dE
    peak_sigma_sheet_mS = np.max(np.abs(d_sigma_sheet_S)) * 1e3

    mu_bulk_eh = 1900.0
    n_sheet_cm2 = np.max(np.abs(d_sigma_sheet_S)) / (E_CHARGE * mu_bulk_eh)
    rel_fluence = np.cos(np.deg2rad(2.0 * flurot_deg)) ** 2

    print(f"[{label}] (Time range: {t_rel_ps[0]:.1f} to +{t_rel_ps[-1]:.1f} ps)")
    print(f"  Peak |ΔE / E₀|:           {np.max(np.abs(frac_dE))*100:.3f} % (ΔE_peak = {de_peak_mV:.4f} mV)")
    print(f"  Peak Sheet Conductivity:  {peak_sigma_sheet_mS:.4f} mS")
    print(f"  Est. Sheet Carrier Dens.: {n_sheet_cm2:.2e} cm⁻² (for μ_eh = 1900 cm²/Vs)")
    print(f"  Rise Width (σ_IRF):       {sigma_irf_fit:.2f} ± {sigma_err_ps:.2f} ps")
    print(f"  Carrier Lifetime (τ_rec): {tau_rec_ps:.1f} ± {tau_err_ps:.1f} ps\n")

    optp_results.append({
        "label": label,
        "rel_fluence": rel_fluence,
        "t_rel": t_rel_ps,
        "de_corr": de_corr,
        "sigma_mS": d_sigma_sheet_S * 1e3,
        "peak_sigma_mS": peak_sigma_sheet_mS,
        "t_dense": t_dense,
        "y_fit_dense": y_fit_dense,
        "sigma_fit_dense": sigma_fit_dense,
        "tau_ps": tau_rec_ps,
        "sigma_irf": sigma_irf_fit,
    })


# =====================================================================
# FIGURE 1: EQUILIBRIUM THz-TDS DIELECTRIC & CONDUCTIVITY
# =====================================================================
fig1, ax1 = plt.subplots(2, 2, figsize=(12, 8))
fig1.suptitle("Figure 1: Equilibrium Silicon THz-TDS (True ps Time Axis, d = 0.51 mm)", fontsize=12)

ax1[0, 0].plot(t_rel_tds, y_ref_win, label="Reference N₂ (t₀ = 0 ps)")
ax1[0, 0].plot(t_rel_tds, y_sam_win, label="Sample Si (Δt ≈ 4.0 ps)")
ax1[0, 0].set_title("Time-Domain Pulses (Anchored at THz Peak t₀)")
ax1[0, 0].set_xlabel("Delay t - t₀ (ps)")
ax1[0, 0].set_ylabel("Amplitude (mV)")
ax1[0, 0].legend()
ax1[0, 0].grid(True, alpha=0.3)

ax1_n = ax1[0, 1]
ax1_k = ax1_n.twinx()
l1, = ax1_n.plot(freqs_thz[valid], n_tds[valid], color="tab:blue", label="n (Real)")
l2, = ax1_k.plot(freqs_thz[valid], kappa_tds[valid], color="tab:red", linestyle="--", label="κ (Extinction)")
ax1_n.set_title("Complex Refractive Index ñ = n - iκ")
ax1_n.set_xlabel("Frequency (THz)")
ax1_n.set_ylabel("Refractive Index n", color="tab:blue")
ax1_k.set_ylabel("Extinction κ", color="tab:red")
ax1_n.legend(handles=[l1, l2], loc="best")
ax1_n.grid(True, alpha=0.3)

ax1_e1 = ax1[1, 0]
ax1_e2 = ax1_e1.twinx()
l3, = ax1_e1.plot(freqs_thz[valid], eps1_tds[valid], color="tab:green", label="ε₁ (Real)")
l4, = ax1_e2.plot(freqs_thz[valid], eps2_tds[valid], color="tab:orange", linestyle="--", label="ε₂ (Imag)")
ax1_e1.set_title("Equilibrium Dielectric Function ε̃ = ε₁ - iε₂")
ax1_e1.set_xlabel("Frequency (THz)")
ax1_e1.set_ylabel("Real Permittivity ε₁", color="tab:green")
ax1_e2.set_ylabel("Imag Permittivity ε₂", color="tab:orange")
ax1_e1.legend(handles=[l3, l4], loc="best")
ax1_e1.grid(True, alpha=0.3)

ax1[1, 1].plot(freqs_thz[valid], sigma1_tds[valid], label="σ₁ (Real)")
ax1[1, 1].plot(freqs_thz[valid], sigma2_tds[valid], "--", label="σ₂ (Imag)")
ax1[1, 1].axhline(0, color="gray", linewidth=0.8)
ax1[1, 1].set_title("Equilibrium THz Conductivity σ̃(ω)")
ax1[1, 1].set_xlabel("Frequency (THz)")
ax1[1, 1].set_ylabel("Conductivity (S/cm)")
ax1[1, 1].legend()
ax1[1, 1].grid(True, alpha=0.3)

plt.tight_layout()


from mpl_toolkits.axes_grid1.inset_locator import inset_axes, mark_inset

# =====================================================================
# FIGURE 2: FULL-RANGE OPTP DYNAMICS WITH INLAY ZOOM & CLEAN TOP LEGEND
# =====================================================================
if optp_results:
    fig2, ax2 = plt.subplots(2, 2, figsize=(13.5, 9.8))
    fig2.suptitle("Figure 2: OPTP Pump-Probe Dynamics (Full Range + t₀ Inlay Zoom)", fontsize=13, y=0.98)

    colors = ["tab:blue", "tab:red", "tab:green", "tab:purple"]

    # Create zoomed inlay axes inside the open middle space of ax2[0, 0] and ax2[0, 1]
    ax_in_de = inset_axes(ax2[0, 0], width="46%", height="44%", loc="center right", borderpad=1.8)
    ax_in_sig = inset_axes(ax2[0, 1], width="46%", height="44%", loc="center right", borderpad=1.8)

    for idx, res in enumerate(optp_results):
        c = colors[idx % len(colors)]

        # (1) Main Full-Range ΔE(t) + Fit
        ax2[0, 0].plot(res["t_rel"], res["de_corr"], "o", markersize=3.5, color=c, alpha=0.75, label=res["label"])
        ax2[0, 0].plot(res["t_dense"], res["y_fit_dense"], "-", linewidth=1.8, color=c,
                       label=f"{res['label']} Fit (σ={res['sigma_irf']:.1f} ps, τ={res['tau_ps']:.0f} ps)")

        # Inlay 1: Zoomed ΔE(t) around t0 (-6 to +25 ps)
        ax_in_de.plot(res["t_rel"], res["de_corr"], "o", markersize=3, color=c, alpha=0.8)
        ax_in_de.plot(res["t_dense"], res["y_fit_dense"], "-", linewidth=1.5, color=c)

        # (2) Main Full-Range Sheet Conductivity Δσ_s(t) + Fit
        ax2[0, 1].plot(res["t_rel"], res["sigma_mS"], "o", markersize=3.5, color=c, alpha=0.75)
        ax2[0, 1].plot(res["t_dense"], res["sigma_fit_dense"], "-", linewidth=1.8, color=c)

        # Inlay 2: Zoomed Δσ_s(t) around t0 (-6 to +25 ps)
        ax_in_sig.plot(res["t_rel"], res["sigma_mS"], "o", markersize=3, color=c, alpha=0.8)
        ax_in_sig.plot(res["t_dense"], res["sigma_fit_dense"], "-", linewidth=1.5, color=c)

        # (3) Normalized Full-Range Dynamics
        norm_sigma = res["sigma_mS"] / np.max(np.abs(res["sigma_mS"]))
        ax2[1, 0].plot(res["t_rel"], norm_sigma, "o-", markersize=3, color=c, label=res["label"])

    # Configure both zoom inlays (-6 ps to +25 ps)
    for ax_in, y_label in [(ax_in_de, "ΔE (mV)"), (ax_in_sig, "Δσₛ (mS)")]:
        ax_in.set_xlim(-6, 25)
        ax_in.axvline(0, color="black", linestyle=":", linewidth=0.9)
        ax_in.axhline(0, color="gray", linewidth=0.6)
        ax_in.set_title("Zoom: -6 to +25 ps", fontsize=8.5, pad=3)
        ax_in.set_xlabel("t - t₀ (ps)", fontsize=7.5, labelpad=1)
        ax_in.set_ylabel(y_label, fontsize=7.5, labelpad=1)
        ax_in.tick_params(labelsize=7)
        ax_in.grid(True, alpha=0.3)

    mark_inset(ax2[0, 0], ax_in_de, loc1=2, loc2=3, fc="none", ec="0.45", linestyle="--", linewidth=0.8)
    mark_inset(ax2[0, 1], ax_in_sig, loc1=2, loc2=3, fc="none", ec="0.45", linestyle="--", linewidth=0.8)

    # (4) Peak Sheet Conductivity vs. Relative Pump Fluence cos^2(2 * FluRot)
    fluences = np.array([r["rel_fluence"] for r in optp_results])
    peak_sigmas = np.array([r["peak_sigma_mS"] for r in optp_results])
    order = np.argsort(fluences)

    ax2[1, 1].plot(fluences[order], peak_sigmas[order], "s-", markersize=7, color="tab:blue", label="Measured Peak Δσₛ")
    if len(fluences) > 1 and fluences[order][0] > 0:
        slope_lin = peak_sigmas[order][0] / fluences[order][0]
        f_line = np.linspace(0, max(fluences) * 1.05, 50)
        ax2[1, 1].plot(f_line, slope_lin * f_line, "--", color="gray", label="Constant-Mobility Linear Scaling")

    for row in range(2):
        for col in range(2):
            if not (row == 1 and col == 1):
                ax2[row, col].axvline(0, color="black", linestyle=":", linewidth=1.0,
                                      label="t₀ (Pump Arrival)" if row == 0 and col == 0 else "")
                ax2[row, col].axhline(0, color="gray", linewidth=0.7)

    # Single shared legend banner at the top of the figure (zero overlap with titles)
    handles, labels = ax2[0, 0].get_legend_handles_labels()
    fig2.legend(handles, labels, loc="upper center", bbox_to_anchor=(0.5, 0.945),
                ncol=3, fontsize=8, frameon=True)

    ax2[0, 0].set_title("Full-Range OPTP Differential Signal ΔE(t) & Fit", pad=8)
    ax2[0, 0].set_xlabel("Pump-Probe Delay t - t₀ (ps)")
    ax2[0, 0].set_ylabel("ΔE (mV)")
    ax2[0, 0].grid(True, alpha=0.3)

    ax2[0, 1].set_title("Full-Range Transient Sheet Conductivity Δσₛ(t) & Fit", pad=8)
    ax2[0, 1].set_xlabel("Pump-Probe Delay t - t₀ (ps)")
    ax2[0, 1].set_ylabel("Δσₛ (mS)")
    ax2[0, 1].grid(True, alpha=0.3)

    ax2[1, 0].set_title("Normalized Dynamics (Pre-t₀ Baseline & Post-t₀ Decay)", pad=8)
    ax2[1, 0].set_xlabel("Pump-Probe Delay t - t₀ (ps)")
    ax2[1, 0].set_ylabel("Normalized Δσₛ")
    ax2[1, 0].legend(fontsize=8)
    ax2[1, 0].grid(True, alpha=0.3)

    ax2[1, 1].set_title("Peak Sheet Conductivity vs. Relative Fluence cos²(2·FluRot)", pad=8)
    ax2[1, 1].set_xlabel("Relative Pump Fluence cos²(2·FluRot)")
    ax2[1, 1].set_ylabel("Peak Sheet Conductivity Δσₛ (mS)")
    ax2[1, 1].legend(fontsize=8)
    ax2[1, 1].grid(True, alpha=0.3)

    # Leave generous headroom (top=0.81) below the suptitle + shared legend banner
    plt.subplots_adjust(left=0.06, right=0.97, top=0.81, bottom=0.06, wspace=0.22, hspace=0.28)

plt.show()
