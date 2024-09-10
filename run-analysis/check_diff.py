import pandas as pd
import argparse

def compare_csv_files(file1, file2, output_file):
    # Read the first CSV file into a DataFrame
    df1 = pd.read_csv(file1)

    # Read the second CSV file into a DataFrame
    df2 = pd.read_csv(file2)

    # Drop the 'real_time' column from both DataFrames
    df1 = df1.drop(columns=['real_time'])
    df2 = df2.drop(columns=['real_time'])

    # Sort both DataFrames to ensure they are compared correctly
    df1 = df1.sort_values(by=['ts', 'LP', 'src_id']).reset_index(drop=True)
    df2 = df2.sort_values(by=['ts', 'LP', 'src_id']).reset_index(drop=True)

    # Find rows that are different
    diff_df = df1[df1 != df2]

    # Drop rows where all values are NaN (which means they are identical)
    diff_df = diff_df.dropna(how='all')

    # Print differences to a file
    diff_df.to_csv(output_file, index=False)

    print(f"Differences have been written to '{output_file}'")

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description='Compare two CSV files and output differences.')
    parser.add_argument('file1', type=str, help='Path to the first CSV file')
    parser.add_argument('file2', type=str, help='Path to the second CSV file')
    parser.add_argument('--output', type=str, default='differences.csv', help='Output file for differences')

    args = parser.parse_args()

    compare_csv_files(args.file1, args.file2, args.output)