import pandas as pd
import matplotlib.pyplot as plt
import os
import glob

recordings = glob.glob('/recordings/*.rec')
for rec_file in recordings:
    name = os.path.basename(rec_file)
    base = name.replace('.rec', '')
    current = f"/results/{base}_current.csv"
    previous = f"/results_previous/{base}_previous.csv"

    if not os.path.exists(current) or not os.path.exists(previous):
        continue

    df_current = pd.read_csv(current)
    df_previous = pd.read_csv(previous)

    plt.figure()
    plt.plot(df_current['timestamp'], df_current['predictedSteering'], label='Current Prediction')
    plt.plot(df_current['timestamp'], df_current['groundSteering'], label='Ground Truth')
    plt.plot(df_previous['timestamp'], df_previous['predictedSteering'], label='Previous Prediction')
    plt.xlabel("Timestamp (µs)")
    plt.ylabel("Steering Angle")
    plt.title(base)
    plt.legend()
    plt.savefig(f"/charts/{base}_comparison.png")
