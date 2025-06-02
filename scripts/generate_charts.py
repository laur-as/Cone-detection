import pandas as pd
import matplotlib.pyplot as plt
import os
import glob
import numpy as np
from pathlib import Path

def generate_comparison_chart(current_csv, previous_csv, output_path, recording_name):
    """Generate comparison chart for a single recording"""
    
    # Read CSV files
    try:
        current_df = pd.read_csv(current_csv)
        previous_df = pd.read_csv(previous_csv)
    except Exception as e:
        print(f"Error reading CSV files for {recording_name}: {e}")
        return False
    
    # Create the plot
    plt.figure(figsize=(15, 10))
    
    # Convert timestamps to relative time (microseconds from start)
    if not current_df.empty:
        current_df['relative_time'] = current_df['timestamp'] - current_df['timestamp'].min()
    if not previous_df.empty:
        previous_df['relative_time'] = previous_df['timestamp'] - previous_df['timestamp'].min()
    
    # Plot ground truth (from current - should be same in both)
    if not current_df.empty:
        plt.plot(current_df['relative_time'], current_df['groundSteering'], 
                'k-', linewidth=2, label='Ground Truth (GroundSteeringRequest)', alpha=0.8)
    
    # Plot current commit predictions
    if not current_df.empty:
        plt.plot(current_df['relative_time'], current_df['predictedSteering'], 
                'b-', linewidth=1.5, label='Current Commit Prediction', alpha=0.7)
    
    # Plot previous commit predictions
    if not previous_df.empty:
        plt.plot(previous_df['relative_time'], previous_df['predictedSteering'], 
                'r--', linewidth=1.5, label='Previous Commit Prediction', alpha=0.7)
    
    plt.xlabel('Sample Timestamp (microseconds)')
    plt.ylabel('Steering Value')
    plt.title(f'Steering Comparison - {recording_name}')
    plt.legend()
    plt.grid(True, alpha=0.3)
    
    # Add performance metrics
    if not current_df.empty and not previous_df.empty:
        current_rmse = np.sqrt(np.mean((current_df['groundSteering'] - current_df['predictedSteering'])**2))
        previous_rmse = np.sqrt(np.mean((previous_df['groundSteering'] - previous_df['predictedSteering'])**2))
        
        improvement = ((previous_rmse - current_rmse) / previous_rmse) * 100 if previous_rmse != 0 else 0
        
        textstr = f'Current RMSE: {current_rmse:.4f}\nPrevious RMSE: {previous_rmse:.4f}\nImprovement: {improvement:.2f}%'
        props = dict(boxstyle='round', facecolor='wheat', alpha=0.8)
        plt.text(0.02, 0.98, textstr, transform=plt.gca().transAxes, fontsize=10,
                verticalalignment='top', bbox=props)
    
    plt.tight_layout()
    plt.savefig(output_path, dpi=300, bbox_inches='tight')
    plt.close()
    
    return True

def main():
    results_dir = "results"
    previous_results_dir = "previous_results"
    charts_dir = "charts"
    
    # Create charts directory
    os.makedirs(charts_dir, exist_ok=True)
    
    # Find all current result files
    current_files = glob.glob(f"{results_dir}/*_current.csv")
    
    performance_summary = []
    
    for current_file in current_files:
        # Extract recording name
        filename = os.path.basename(current_file)
        recording_name = filename.replace('_current.csv', '')
        
        # Find corresponding previous file
        previous_file = f"{previous_results_dir}/{recording_name}_previous.csv"
        
        if os.path.exists(previous_file):
            output_chart = f"{charts_dir}/{recording_name}_comparison.png"
            
            print(f"Generating chart for {recording_name}...")
            
            if generate_comparison_chart(current_file, previous_file, output_chart, recording_name):
                print(f"✓ Chart generated: {output_chart}")
                
                # Calculate performance metrics
                try:
                    current_df = pd.read_csv(current_file)
                    previous_df = pd.read_csv(previous_file)
                    
                    if not current_df.empty and not previous_df.empty:
                        current_rmse = np.sqrt(np.mean((current_df['groundSteering'] - current_df['predictedSteering'])**2))
                        previous_rmse = np.sqrt(np.mean((previous_df['groundSteering'] - previous_df['predictedSteering'])**2))
                        improvement = ((previous_rmse - current_rmse) / previous_rmse) * 100 if previous_rmse != 0 else 0
                        
                        performance_summary.append({
                            'recording': recording_name,
                            'current_rmse': current_rmse,
                            'previous_rmse': previous_rmse,
                            'improvement_percent': improvement
                        })
                except Exception as e:
                    print(f"Error calculating metrics for {recording_name}: {e}")
            else:
                print(f"✗ Failed to generate chart for {recording_name}")
        else:
            print(f"⚠ Previous results not found for {recording_name}")
    
    # Generate summary report
    if performance_summary:
        summary_df = pd.DataFrame(performance_summary)
        summary_df.to_csv(f"{charts_dir}/performance_summary.csv", index=False)
        
        # Generate overall summary chart
        plt.figure(figsize=(12, 8))
        recordings = summary_df['recording']
        improvements = summary_df['improvement_percent']
        
        colors = ['green' if x > 0 else 'red' for x in improvements]
        bars = plt.bar(range(len(recordings)), improvements, color=colors, alpha=0.7)
        
        plt.xlabel('Recording')
        plt.ylabel('Improvement (%)')
        plt.title('Performance Improvement by Recording')
        plt.xticks(range(len(recordings)), recordings, rotation=45)
        plt.axhline(y=0, color='black', linestyle='-', linewidth=0.5)
        plt.grid(True, alpha=0.3)
        
        # Add value labels on bars
        for bar, improvement in zip(bars, improvements):
            height = bar.get_height()
            plt.text(bar.get_x() + bar.get_width()/2., height + (0.1 if height > 0 else -0.5),
                    f'{improvement:.1f}%', ha='center', va='bottom' if height > 0 else 'top')
        
        plt.tight_layout()
        plt.savefig(f"{charts_dir}/overall_performance_summary.png", dpi=300, bbox_inches='tight')
        plt.close()
        
        # Print summary
        avg_improvement = summary_df['improvement_percent'].mean()
        print(f"\n=== PERFORMANCE SUMMARY ===")
        print(f"Average improvement: {avg_improvement:.2f}%")
        print(f"Best improvement: {summary_df['improvement_percent'].max():.2f}% ({summary_df.loc[summary_df['improvement_percent'].idxmax(), 'recording']})")
        print(f"Worst change: {summary_df['improvement_percent'].min():.2f}% ({summary_df.loc[summary_df['improvement_percent'].idxmin(), 'recording']})")

if __name__ == "__main__":
    main()