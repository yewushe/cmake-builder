#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char* target_dir;
    const char* project_name;
    const char* cmake_min_version;
    const char* language;
    int standard;
    char** filenames;
    int file_count;
    int file_capacity;
    char** include_dirs;
    int include_count;
    int include_capacity;
} CMake;

int add_string(char*** list, int* count, int* capacity, char* str) {
    if (*count == *capacity) {
        int new_capacity = (*capacity == 0) ? 10 : (*capacity * 2);
        char** temp = realloc(*list, new_capacity * sizeof(char*));
        if (temp == NULL) {
            perror("Failed to realloc space");
            return 0;
        }
        *list = temp;
        *capacity = new_capacity;
    }

    (*list)[*count] = str;
    (*count)++;
    return 1;
}

int contains_string(char* const* list, int count, const char* target) {
    for (int i = 0; i < count; ++i) {
        if (strcmp(list[i], target) == 0) {
            return 1;
        }
    }
    return 0;
}

int is_source_file(const char* filename, const char* language) {
    const char* dot = strrchr(filename, '.');
    if (dot == NULL) {
        return 0;
    }

    if (strcmp(language, "C") == 0) {
        return strcmp(dot, ".c") == 0;
    } else {
        return strcmp(dot, ".cpp") == 0 ||
               strcmp(dot, ".cc") == 0 ||
               strcmp(dot, ".cxx") == 0 ||
               strcmp(dot, ".c") == 0;
    }
}

int is_header_file(const char* filename, const char* language) {
    const char* dot = strrchr(filename, '.');
    if (dot == NULL) {
        return 0;
    }

    if (strcmp(language, "C") == 0) {
        return strcmp(dot, ".h") == 0;
    } else {
        return strcmp(dot, ".h") == 0 ||
               strcmp(dot, ".hpp") == 0 ||
               strcmp(dot, ".hh") == 0 ||
               strcmp(dot, ".hxx") == 0;
    }
}

void recursive_directory_search(CMake* cmake, const char* current_path) {
    DIR* directory = opendir(current_path);
    if (directory == NULL) {
        perror("Failed to open directory");
        return;
    }

    struct dirent* entry;
    while ((entry = readdir(directory)) != NULL) {
        char* filename = entry->d_name;
        int file_type = entry->d_type;

        if (filename[0] == '.' || strcmp(filename, "build") == 0) {
            continue;
        }

        if (file_type != DT_REG && file_type != DT_DIR) {
            continue;
        }

        char full_path[1024];
        snprintf(full_path, sizeof(full_path), "%s/%s", current_path, filename);

        if (file_type == DT_REG) {
            if (is_source_file(filename, cmake->language)) {
                char* stored_path = malloc(strlen(full_path) + 1);
                if (stored_path == NULL) {
                    perror("Failed to allocate source path");
                    break;
                }
                strcpy(stored_path, full_path);

                if (!add_string(&cmake->filenames, &cmake->file_count, &cmake->file_capacity, stored_path)) {
                    free(stored_path);
                    break;
                }
            } else if (is_header_file(filename, cmake->language)) {
                if (!contains_string(cmake->include_dirs, cmake->include_count, current_path)) {
                    char* stored_dir = malloc(strlen(current_path) + 1);
                    if (stored_dir == NULL) {
                        perror("Failed to allocate include dir");
                        break;
                    }
                    strcpy(stored_dir, current_path);

                    if (!add_string(&cmake->include_dirs, &cmake->include_count, &cmake->include_capacity, stored_dir)) {
                        free(stored_dir);
                        break;
                    }
                }
            }
        } else if (file_type == DT_DIR) {
            recursive_directory_search(cmake, full_path);
        }
    }

    if (closedir(directory) != 0) {
        perror("Failed to close directory");
    }
}

const char* get_relative_path(const char* root_dir, const char* full_path) {
    size_t prefix_len = strlen(root_dir);
    const char* rel_path = full_path + prefix_len;
    if (rel_path[0] == '/') {
        rel_path++;
    }
    if (rel_path[0] == '\0') {
        return ".";
    }
    return rel_path;
}

int generate_cmake_file(const CMake* cmake) {
    if (cmake->file_count == 0) {
        fprintf(stderr, "No source files found. CMakeLists.txt was not generated.\n");
        return 0;
    }

    char output_path[1024];
    snprintf(output_path, sizeof(output_path), "%s/CMakeLists.txt", cmake->target_dir);

    FILE* file = fopen(output_path, "w");
    if (file == NULL) {
        perror("Failed to create CMakeLists.txt");
        return 0;
    }

    fprintf(file, "cmake_minimum_required(VERSION %s)\n", cmake->cmake_min_version);
    fprintf(file, "project(%s LANGUAGES %s)\n\n", cmake->project_name, cmake->language);

    fprintf(file, "set(CMAKE_%s_STANDARD %d)\n", cmake->language, cmake->standard);
    fprintf(file, "set(CMAKE_%s_STANDARD_REQUIRED ON)\n\n", cmake->language);

    fprintf(file, "add_executable(${PROJECT_NAME}\n");
    for (int i = 0; i < cmake->file_count; ++i) {
        const char* rel_path = get_relative_path(cmake->target_dir, cmake->filenames[i]);
        fprintf(file, "    \"%s\"\n", rel_path);
    }
    fprintf(file, ")\n");

    if (cmake->include_count > 0) {
        fprintf(file, "\ntarget_include_directories(${PROJECT_NAME} PRIVATE\n");
        for (int i = 0; i < cmake->include_count; ++i) {
            const char* rel_dir = get_relative_path(cmake->target_dir, cmake->include_dirs[i]);
            fprintf(file, "    \"%s\"\n", rel_dir);
        }
        fprintf(file, ")\n");
    }

    fclose(file);
    printf("Successfully generated %s (%d source(s), %d include dir(s)).\n",
           output_path, cmake->file_count, cmake->include_count);
    return 1;
}

void free_cmake(CMake* cmake) {
    if (cmake == NULL) {
        return;
    }

    if (cmake->filenames != NULL) {
        for (int i = 0; i < cmake->file_count; ++i) {
            free(cmake->filenames[i]);
        }
        free(cmake->filenames);
    }

    if (cmake->include_dirs != NULL) {
        for (int i = 0; i < cmake->include_count; ++i) {
            free(cmake->include_dirs[i]);
        }
        free(cmake->include_dirs);
    }

    free(cmake);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <directory_path> [project_name] [C|CXX] [standard]\n", argv[0]);
        fprintf(stderr, "Example: %s ./my_app my_app C 17\n", argv[0]);
        return 1;
    }

    CMake* project = malloc(sizeof(CMake));
    if (project == NULL) {
        perror("Failed to allocate CMake struct");
        return 1;
    }

    project->target_dir = argv[1];
    project->project_name = (argc >= 3) ? argv[2] : "app";
    project->language = (argc >= 4) ? argv[3] : "C";
    project->standard = (argc >= 5) ? atoi(argv[4]) : 17;
    project->cmake_min_version = "3.16";
    project->filenames = NULL;
    project->file_count = 0;
    project->file_capacity = 0;
    project->include_dirs = NULL;
    project->include_count = 0;
    project->include_capacity = 0;

    recursive_directory_search(project, project->target_dir);

    printf("Source files found (%d):\n", project->file_count);
    for (int i = 0; i < project->file_count; ++i) {
        printf("  %s\n", project->filenames[i]);
    }

    printf("\nInclude directories found (%d):\n", project->include_count);
    for (int i = 0; i < project->include_count; ++i) {
        printf("  %s\n", project->include_dirs[i]);
    }

    generate_cmake_file(project);
    free_cmake(project);
    return 0;
}
