#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int add_file(char*** files, int* count, int* capacity, char* file_path) {
    if (*count == *capacity) {
        *capacity *= 2;
        char** temp = realloc(*files, (*capacity) * sizeof(char*));
        if (temp == NULL) {
            perror("Failed to realloc space");
            return 0;
        }
        *files = temp;
    }

    (*files)[*count] = file_path;
    (*count)++;
    return 1;
}

char** recursive_directory_search(const char* path, int* out_count) {
    DIR* directory = opendir(path);
    if (directory == NULL) {
        perror("Failed to open directory");
        *out_count = 0;
        return NULL;
    }

    int count = 0;
    int capacity = 10;
    char** files = malloc(capacity * sizeof(char*));
    if (files == NULL) {
        perror("Failed to allocate files array");
        closedir(directory);
        *out_count = 0;
        return NULL;
    }

    struct dirent* entry;
    while ((entry = readdir(directory)) != NULL) {
        char* filename = entry->d_name;
        int file_type = entry->d_type;

        if (strcmp(filename, ".") == 0 || strcmp(filename, "..") == 0 || strcmp(filename, ".DS_Store") == 0) {
            continue;
        }

        if (file_type != DT_REG && file_type != DT_DIR) {
            continue;
        }

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", path, filename);

        if (file_type == DT_REG) {
            char* stored_path = malloc(strlen(full_path) + 1);
            if (stored_path == NULL) {
                perror("Failed to allocate path string");
                break;
            }
            strcpy(stored_path, full_path);

            if (!add_file(&files, &count, &capacity, stored_path)) {
                free(stored_path);
                break;
            }
        } else if (file_type == DT_DIR) {
            int sub_count = 0;
            char** sub_files = recursive_directory_search(full_path, &sub_count);

            if (sub_files != NULL) {
                for (int i = 0; i < sub_count; ++i) {
                    if (!add_file(&files, &count, &capacity, sub_files[i])) {
                        for (int j = i; j < sub_count; ++j) {
                            free(sub_files[j]);
                        }
                        break;
                    }
                }
                free(sub_files);
            }
        }
    }

    if (closedir(directory) != 0) {
        perror("Failed to close directory");
    }

    *out_count = count;
    return files;
}

char* find_entry_file(char** files, int count) {
    for (int i = 0; i < count; ++i) {
        FILE* file = fopen(files[i], "r");
        if (file == NULL) {
            perror("Failed to open file");
            continue;
        }

        char line[1024];
        while (fgets(line, sizeof(line), file) != NULL) {
            if (strstr(line, "int main(") != NULL) {
                char* filename_entry = malloc(strlen(files[i]) + 1);
                if (filename_entry != NULL) {
                    strcpy(filename_entry, files[i]);
                }
                fclose(file);
                return filename_entry;
            }
        }

        fclose(file);
    }

    return NULL;
}

int main(int argc, char* argv[]) {

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <directory_path>\n", argv[0]);
        return 1;
    }

    int file_count = 0;
    char** files = recursive_directory_search(argv[1], &file_count);

    if (files != NULL) {
        char* filename_entry = find_entry_file(files, file_count);

        if (filename_entry != NULL) {
            printf("Entry: %s\n", filename_entry);
            free(filename_entry);
        } else {
            printf("No entry file found.\n");
        }

        printf("\nAll files found (%d):\n", file_count);
        for (int i = 0; i < file_count; ++i) {
            printf("  %s\n", files[i]);
        }

        for (int i = 0; i < file_count; ++i) {
            free(files[i]);
        }
        free(files);
    }

    return 0;
}
