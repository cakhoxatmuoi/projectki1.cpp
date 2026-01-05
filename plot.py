import os
import sys
import traceback
from typing import List
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt

# --- optional imports ---
smooth_spline = False
gauss_available = False
try:
    from scipy.interpolate import make_interp_spline
    smooth_spline = True
except Exception:
    try:
        from scipy.ndimage import gaussian_filter1d
        gauss_available = True
    except Exception:
        pass

# ==== CONFIG ====
CSV_PATH = "data.csv"
OUT_DIR = "graphs"
MAX_DAYS = 50
XTICK_STEP = 5
DPI = 200
# =================

def try_read_csv(path: str) -> pd.DataFrame:
    tries = [
        {"encoding": "utf-8-sig", "sep": ","},
        {"encoding": "utf-8", "sep": ","},
        {"encoding": "cp1252", "sep": ","},
        {"encoding": "utf-8-sig", "sep": ";"},
        {"encoding": "utf-8", "sep": ";"},
    ]
    last_err = None
    for t in tries:
        try:
            df = pd.read_csv(path, encoding=t["encoding"], sep=t["sep"])
            print(f"-> Đọc CSV thành công: encoding={t['encoding']} sep='{t['sep']}'")
            return df
        except Exception as e:
            last_err = e
    raise last_err
    
def normalize_cols(cols: List[str]) -> List[str]:
    # normalize: strip, lower, replace diacritics-ish, replace spaces and slashes
    out = []
    for c in cols:
        s = str(c).strip().lower()
        s = s.replace("", "").replace("/", "").replace("\\", "_")
        out.append(s)
    return out

def find_best_col(cols_norm: List[str], candidates: List[str]) -> str:
    for cand in candidates:
        if cand.lower() in cols_norm:
            return cols_norm[cols_norm.index(cand.lower())]
    # partial matches
    for cand in candidates:
        for c in cols_norm:
            if cand.lower() in c:
                return c
    return None

def safe_name(s: str) -> str:
    return "".join(ch if ch.isalnum() or ch in (" ", "", "-") else "" for ch in s). strip().replace(" ", "_")

def ensure_outdir(d):
    os.makedirs(d, exist_ok=True)

def main():
    try:
        print("Working dir: ", os.getcwd())
        if not os.path.exists(CSV_PATH):
            print(f" Không tìm thấy file '{CSV_PATH}'. Hãy đặt file CSV cùng thư mục hoặc sửa CSV_PATH.")
            sys.exit(1)
        
        df = try_read_csv(CSV_PATH)
        print("Columns raw:", list(df.columns[:50]))

        # normalize column names map
        cols_orig = list(df.columns)
        cols_norm = normalize_cols(cols_orig)
        col_map = dict(zip(cols_norm, cols_orig)) # normalized -> original

        # detect columns
        city_candidates = ["cityname", "city", "tinh", "tỉnh", "province", "location", "city_name"]
        date_candidates = ["date", "ngay", "ngày", "day"]
        f0_candidates = ["f0", "f_0", "susceptible", "s", "so_ca_f0", "số_ca_f0"]
        f1_candidates = ["f1", "f_1", "infected", "i", "so_ca_f1", "số_ca_f1"]
        rec_candidates = ["recover", "recovered", "recoverd", "recovery", "recoveries", "recover_", "recover__"]

        city_col_norm = find_best_col(cols_norm, city_candidates)
        date_col_norm = find_best_col(cols_norm, date_candidates)
        f0_col_norm = find_best_col(cols_norm, f0_candidates)
        f1_col_norm = find_best_col(cols_norm, f1_candidates)
        rec_col_norm = find_best_col(cols_norm, rec_candidates)

        print("Detected normalized columns:")
        print(" city:", city_col_norm)
        print(" date:", date_col_norm)
        print(" f0:", f0_col_norm)
        print(" f1:", f1_col_norm)
        print(" recover:", rec_col_norm)

        # If none found for numeric columns, try to find any numeric-like column names
        if not (f0_col_norm or f1_col_norm or rec_col_norm):
            # search for columns whose values are numeric-able
            for cn in cols_norm:
                try:
                    test = pd.to_numeric(df[col_map[cn]].dropna().astype(str).str.replace(',', '').str.replace('.', ''), errors='coerce')
                    if test.notna().any():
                        if not f0_col_norm:
                            f0_col_norm = cn
                        elif not f1_col_norm:
                            f1_col_norm = cn
                        elif not rec_col_norm:
                            rec_col_norm = cn
                except Exception:
                    pass

        # require city and date at least
        if not city_col_norm or not date_col_norm:
            raise KeyError("Không tìm thấy cột tên thành phố hoặc cột ngày. In ra header để kiểm tra.")
            
        # map to original names
        city_col = col_map[city_col_norm]
        date_col = col_map[date_col_norm]
        f0_col = col_map[f0_col_norm] if f0_col_norm else None
        f1_col = col_map[f1_col_norm] if f1_col_norm else None
        rec_col = col_map[rec_col_norm] if rec_col_norm else None

        print("Using actual columns: city_col, date_col, f0_col, f1_col, rec_col")

        # parse date
        df[date_col] = pd.to_datetime(df[date_col].astype(str).str.strip(), dayfirst = True, errors= 'coerce')
        if df[date_col].isna().all():
            print("Không parse được cột Date sang datetime. In 10 giá trị đầu để debug:")
            print(df[date_col].astype(str).head(10))
            raise ValueError("Date parsing failed.")

        # convert numeric columns safely
        numeric_cols = [c for c in (f0_col, f1_col, rec_col) if c]
        for c in numeric_cols:
            # remove thousand separators and any non-digit chars except dot and minus
            df[c] = df[c].astype(str).str.replace(r"[^\d\.\-]", "", regex=True)
            df[c] = pd.to_numeric(df[c], errors='coerce')

        # create output folder
        ensure_outdir(OUT_DIR)

        cities = df[city_col].astype(str).str.strip().unique()
        print(f"Found {len(cities)} cities (sample):", cities[:10])

        for city in cities:
            dfc = df[df[city_col].astype(str).str.strip() == str(city).strip()].copy()
            if dfc.empty:
                print(f" - skip {city}: empty")
                continue
            dfc = dfc.sort_values(by=date_col).reset_index(drop=True)
            dfc = dfc.head(MAX_DAYS)
            x_index = np.arange(1, len(dfc) + 1)
            # prepare y series (if missing, fill with zeros)
            def get_series(col):
                if col and col in dfc.columns:
                    return dfc[col].astype(float).to_numpy()
                else:
                    return np.zeros(len(dfc))

            y_f0 = get_series(f0_col)
            y_f1 = get_series(f1_col)
            y_rec = get_series(rec_col)

            # if all values are nan or zero, skip
            if (np.isnan(y_f0).all() if y_f0.size>0 else True) and \
                (np.isnan(y_f1).all() if y_f1.size>0 else True) and \
                (np.isnan(y_rec).all() if y_rec.size>0 else True):
                print(f" - skip {city}: no numeric data")
                continue

            # replace nan with 0 for plotting (or interpolate)
            y_f0 = np.nan_to_num(y_f0, nan=0.0)
            y_f1 = np.nan_to_num(y_f1, nan=0.0)
            y_rec = np.nan_to_num(y_rec, nan=0.0)

            # smoothing / curve
            X_plot = x_index
            Yf0_plot = y_f0
            Yf1_plot = y_f1
            Yrec_plot = y_rec

            if smooth_spline and len(x_index) >= 3:
                try:
                    X_new = np.linspace(x_index.min(), x_index.max(), 300)
                    spline0 = make_interp_spline(x_index, y_f0, k=3)
                    spline1 = make_interp_spline(x_index, y_f1, k=3)
                    spline2 = make_interp_spline(x_index, y_rec, k=3)
                    Yf0_plot = spline0(X_new)
                    Yf1_plot = spline1(X_new)
                    Yrec_plot = spline1(X_new)
                    X_plot = X_new
                except Exception as e:
                    print("Spline failed, fallback to gaussian or raw. Err:", e)
                    if gauss_available:
                        Yf0_plot = gaussian_filter1d(y_f0, sigma=2)
                        Yf1_plot = gaussian_filter1d(y_f1, sigma=2)
                        Yrec_plot = gaussian_filter1d(y_rec, sigma=2)
                        X_plot = x_index
                    else:
                        X_plot = x_index
            elif gauss_available:
                Yf0_plot = gaussian_filter1d(y_f0, sigma=2)
                Yf1_plot = gaussian_filter1d(y_f1, sigma=2)
                Yrec_plot = gaussian_filter1d(y_rec, sigma=2)
                X_plot = x_index
            else:
                X_plot = x_index

            # plot
            # plot (đường mượt hơn, không có chấm)
            plt.figure(figsize=(9,6))
            plt.plot(X_plot, Yf0_plot, label=(f0_col or "F0"), color='red', linewidth=2.5, linestyle='-')
            plt.plot(X_plot, Yf1_plot, label=(f1_col or "F1"), color='blue', linewidth=2.5, linestyle='-')
            plt.plot(X_plot, Yrec_plot, label=(rec_col or "Recover"), color='green', linewidth=2.5, linestyle='-')
            # plot (đường mượt hơn, không có chấm)
            plt.figure(figsize=(9,6))
            plt.plot(X_plot, Yf0_plot, label=(f0_col or "F0"), color='red', linewidth=2.5, linestyle='-')
            plt.plot(X_plot, Yf1_plot, label=(f1_col or "F1"), color='blue', linewidth=2.5, linestyle='-')
            plt.plot(X_plot, Yrec_plot, label=(rec_col or "Recover"), color='green', linewidth=2.5, linestyle='-')

            plt.xlabel("Ngày (1..50)")
            plt.ylabel("Số ca")
            start = dfc[date_col].min().strftime("%d/%m/%Y") if not dfc[date_col].isna().all() else ""
            end = dfc[date_col].max().strftime("%d/%m/%Y") if not dfc[date_col].isna().all() else ""
            title_city = str(city)
            plt.title(f"Mô phỏng SIR - {title_city}\nTừ ngày {start} đến {end}", fontsize=12, fontweight='bold')

            # xticks 0..MAX_DAYS step XTICK_STEP but ensure within length
            max_x = MAX_DAYS
            plt.xlim(1, MAX_DAYS)
            xticks = list(range(0, max_x+1, XTICK_STEP))
            plt.xticks(xticks)
            plt.grid(True, linestyle=':', alpha=0.6)
            plt.legend(loc='center left', bbox_to_anchor=(1, 0.5))
            plt.tight_layout(rect=[0,0,0.8,1])

            fname = safe_name(title_city) + ".png"
            outpath = os.path.join(OUT_DIR, fname)
            plt.savefig(outpath, dpi=DPI, bbox_inches='tight')
            plt.close()
            print(f" - saved: {outpath}")

        print("Done. Check folder:", OUT_DIR)
        if not smooth_spline and not gauss_available:
            print("Note: scipy not installed => no smoothing spline or gaussian; consider 'pip install scipy' for nicer curves.")

    except Exception as e:
        print("=== ERROR ===")
        traceback.print_exc()
        print("If you still have issues, paste here:")
        print(" - The first 10 rows of your CSV (header + 9 rows), or ")
        print(" - The exact terminal output above.")

if __name__ == "__main__":
     main()