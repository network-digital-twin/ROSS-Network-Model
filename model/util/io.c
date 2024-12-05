#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>  // For reading directories
#include <sys/stat.h>
#include <unistd.h>  // For unlink (removing files)
#include "../network.h"

// Function to merge files
void merge_files(const char *dir_path, const char *merged_filename, const char *header) {
    DIR *dir;
    struct dirent *entry;
    char filepath[512];
    FILE *outfile, *infile;
    char buffer[1024];
    size_t n;

    // Open the merged output file in write mode
    outfile = fopen(merged_filename, "w");
    if (!outfile) {
        perror("Failed to open merged file");
        exit(EXIT_FAILURE);
    }

    // Open the directory
    if ((dir = opendir(dir_path)) == NULL) {
        perror("Failed to open directory");
        exit(EXIT_FAILURE);
    }

    // Write the header to the merged file
    if(header != NULL) {
        fprintf(outfile, "%s\n", header);
    }

    // Loop through all the files in the directory
    while ((entry = readdir(dir)) != NULL) {
        // Skip the special "." and ".." directories
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0)
            continue;

        // Construct the full file path
        snprintf(filepath, sizeof(filepath), "%s/%s", dir_path, entry->d_name);

        // Open the current file for reading
        infile = fopen(filepath, "r");
        if (!infile) {
            perror("Failed to open input file");
            continue;  // Skip to the next file if open fails
        }

        // Copy the contents of the current file to the merged file
        while ((n = fread(buffer, 1, sizeof(buffer), infile)) > 0) {
            fwrite(buffer, 1, n, outfile);
        }

        // Close the input file
        fclose(infile);

        // Delete the current file after merging
        if (remove(filepath) != 0) {
            perror("Failed to delete file");
        }
    }

    // Close the directory and output file
    closedir(dir);
    fclose(outfile);

    printf("All files merged into %s and deleted.\n", merged_filename);

        // Now remove the directory since it should be empty
    if (rmdir(dir_path) != 0) {
        perror("Failed to remove directory");
    } else {
        printf("Directory %s removed.\n", dir_path);
    }
}