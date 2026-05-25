#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <ctype.h>
#include <errno.h>
#include <stdbool.h>
#include "wsh.h"

int compare_str_arrays(char **arr1, char **arr2){
    int i = 0;
    while (arr1[i] != NULL){
        if (arr2[i] == NULL){
            return -1; // We have reached the end of second array
        }
        if (strcmp(arr1[i], arr2[i]) != 0){
            return -1; // Strings diverge
        }
        i += 1;
    }

    if (arr2[i] == NULL){
        return 0;
    }
    else{
        return -1;
    }
}

int is_numeric(char *str){
    // Check if string is NULL or empty
    if (str == NULL || str[0] == '\0') return -1;

    // Check if it is 0
    if (str[0] == '0'){
        if (str[1] == '\0'){
            return 0;
        }
        else{
            return -1;
        }
    }

    // Traverse string
    for (size_t i = 0; i < strlen(str); i ++){
        if (isdigit(str[i]) == 0){
            return -1; // First character that is not numeric
        }
    }

    return 0;
}

int check_buffer(char *buffer){
    for (size_t i = 0; i < strlen(buffer); i ++){
        if (buffer[i] == ' '){
            continue;
        }
        else if (buffer[i] == '#' || buffer[i] == '\n'){
            return -1;
        }
        else{
            return 0;
        }
    }

    return -1;
}

/**
 */
int get_dict_index(char *key, container *heap){
    // Traverse all pairs
    pair **shell_vars = heap->shell_vars;
    int len = heap->shell_vars_capacity;

    for (int i = 0; i < len; i ++){
        if (shell_vars[i] == NULL) continue;
        if (strcmp(key, shell_vars[i]->key) == 0){
            return i; // Found exact match!
        }
    }
    
    // We haven't found the match
    return -1;
}

char *get_value(char *key, container *heap){
    // Check in environmental variables
    char *value = getenv(key);
    if (value != NULL){
        return value;
    }

    // Check in local variables
    int index = get_dict_index(key, heap);
    if (index >= 0){
        return heap->shell_vars[index]->value;
    }

    // It is not present
    return NULL;
}

container *initialize_heap(){
    // Initialize heap
    container *heap = malloc(sizeof(container));
    if (heap == NULL){
        exit(-1);
    }

    // Initialize params array
    char **params = malloc(sizeof(char *) * PARAMS_COUNT);
    if (params == NULL){
        free(heap);
        exit(-1);
    }
    for (int i = 0; i < PARAMS_COUNT; i ++) params[i] = NULL;
    heap->params = params;

    // Allocate space for redirect info structure
    redirect_container *redirect_info = malloc(sizeof(redirect_container));
    if (redirect_info == NULL){
        free(params);
        free(heap);
        exit(-1);
    }
    heap->redirect_info = redirect_info;

    // Initialize shell vars dict
    pair **shell_vars = malloc(sizeof(pair *) * SHELL_VARS_CAPACITY);
    if (shell_vars == NULL){
        free(params);
        free(redirect_info);
        free(heap);
        exit(-1);
    }
    for (int i = 0; i < SHELL_VARS_CAPACITY; i ++) shell_vars[i] = NULL;
    heap->shell_vars = shell_vars;
    heap->shell_vars_capacity = SHELL_VARS_CAPACITY;

    // Initialize history
    heap->history = NULL;
    heap->history_capacity = HISTORY_CAPACITY;
    heap->history_len = 0;


    return heap;
}

void free_str_array(char **arr){
    if (arr == NULL) return;

    int i = 0;
    while (arr[i] != NULL){
        free(arr[i]);
        i += 1;
    }

    free(arr);
}

void free_heap(container *heap){
    if (heap == NULL) return;

    // Free params array
    if (heap->params != NULL){
        char **params = heap->params;
        int len = PARAMS_COUNT;
        for (int i = 0; i < len; i ++){
            if (params[i] != NULL) free(params[i]); // Free each str
        }

        free(params);
    }

    // Free redirect information
    if (heap->redirect_info != NULL) free(heap->redirect_info);

    // Free shell vars dictionary
    if (heap->shell_vars != NULL){
        pair **shell_vars = heap->shell_vars;
        int len = heap->shell_vars_capacity;
        for (int i = 0; i < len; i ++){
            if (shell_vars[i] != NULL){
                // Free key, and value
                char *key = shell_vars[i]->key;
                char *value = shell_vars[i]->value;
                if (key != NULL) free(key);
                if (value != NULL) free(value);

                // Free memory for pair
                free(shell_vars[i]);
            }
        }

        free(shell_vars);
    }

    // Free history
    if (heap->history != NULL){
        node *head = heap->history;
        int len = heap->history_len;
        for (int i = 0; i < len; i ++){
            if (head == NULL) break;

            free_str_array(head->params);
            node *dummy = head->next;
            free(head);
            head = dummy;
        }
    }

    free(heap);
}

void wrapper(void (*function_ptr)(container*), container *heap){
    char **params = heap->params;
    redirect_container *redirect_info = heap->redirect_info;
    if (redirect_info->type > 0){
        int type = redirect_info->type;
        int file_index = redirect_info->file_index;
        int file_descriptor = redirect_info->file_descriptor;
        int token_index = redirect_info->token_index;

        char *file_name = params[token_index] + file_index;
        int fd = -1;
        if (type == REDIRECT_INPUT || type == REDIRECT_OUTPUT || type == APPEND_OUTPUT){
            if (type == REDIRECT_OUTPUT){
                // Open the file with write permission
                fd = open(file_name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            }
            else if (type == REDIRECT_INPUT){
                // Open file in read only
                fd = open(file_name, O_RDONLY, 0644);
            }
            else{
                // Open file in append mode
                fd = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644);
            }

            if (fd < 0){
                heap->error_code = -1;
                return;
            }
            
            // Save previous contents of the file descriptor
            int save_fd = dup(file_descriptor);

            // Redirecting file descriptors
            if (dup2(fd, file_descriptor) < 0){
                heap->error_code = -1;
                return;
            }

            // Modify params to exclude that token
            free(params[token_index]); 
            params[token_index] = NULL;

            // Call main function
            (*function_ptr)(heap);

            // Restore previous file descriptor
            if (dup2(save_fd, file_descriptor) < 0){
                heap->error_code = -1;
                close(fd);
                return;
            }
            
            close(save_fd);
            close(fd);
        }
        else{
            if (type == REDIRECT_OUTPUT_ERROR){
                // Open the file with write permission
                fd = open(file_name, O_WRONLY | O_CREAT | O_TRUNC, 0644);
            }
            else if (type == APPEND_OUTPUT_ERROR){
                // Open the file with append permission
                fd = open(file_name, O_WRONLY | O_CREAT | O_APPEND, 0644);
            }

            if (fd < 0){
                heap->error_code = -1;
                return;
            }   

            // Save stdout and stderr
            int save_stdout = dup(STDOUT_FILENO);
            int save_stderr = dup(STDERR_FILENO);

            // Redirecting file descriptors one by one
            if (dup2(fd, STDOUT_FILENO) < 0){
                heap->error_code = -1;
                close(fd);
                return;
            }
            if (dup2(fd, STDERR_FILENO) < 0){
                heap->error_code = -1;
                close(fd);
                return;
            }

            // Modify params to exclude that token
            free(params[token_index]); 
            params[token_index] = NULL;

            // Perform main function
            (*function_ptr)(heap);

            // Return previous file descriptors
            if (dup2(save_stdout, STDOUT_FILENO) < 0){
                heap->error_code = -1;
                close(fd);
                return;
            }
            if (dup2(save_stderr, STDERR_FILENO) < 0){
                heap->error_code = -1;
                close(fd);
                return;
            }

            close(save_stdout); 
            close(save_stderr); 
            close(fd);
        }
    }
    // Execute function normally
    else{
        (*function_ptr)(heap);
    }
}

void set_redirect_info(int *result, container *heap){
    heap->redirect_info->type = result[0];
    heap->redirect_info->file_index = result[1];
    heap->redirect_info->file_descriptor = result[2];
    heap->redirect_info->token_index = result[3];
}

void get_redirect_info(char *str, int *result){
    char buffer[BUFFER_SIZE];
    strcpy(buffer, str);

    if (buffer[0] == '&'){
        if (buffer[1] != '>'){
            result[0] = -1;
        }
        else{
            if (buffer[2] == '>'){
                result[0] = APPEND_OUTPUT_ERROR;
                result[1] = 3;
                result[2] = -1;
            }
            else{
                result[0] = REDIRECT_OUTPUT_ERROR;
                result[1] = 2;
                result[2] = -1;
            }
        }
        return;
    }

    for (size_t i = 0; i < strlen(buffer); i ++){
        if (buffer[i] == '<'){
            // Check if there is a number
            if (i == 0){
                result[0] = REDIRECT_INPUT;
                result[1] = 1;
                result[2] = STDIN_FILENO;
                return;
            }

            // Check if the user provided file descriptor is valid
            buffer[i] = '\0';
            if (is_numeric(buffer) < 0){
                result[0] = -1;
                return;
            }

            // Record results
            result[0] = REDIRECT_INPUT;
            result[1] = i + 1;
            result[2] = atoi(buffer);
            return;
        }

        else if (buffer[i] == '>'){
            // Check if there is a number
            if (i == 0){
                result[0] = buffer[i + 1] != '>' ? REDIRECT_OUTPUT : APPEND_OUTPUT;
                result[1] = buffer[i + 1] != '>' ? (i + 1) : (i + 2);
                result[2] = STDOUT_FILENO;
                return;
            }

            // Check if the user provided file descriptor is valid
            buffer[i] = '\0';
            if (is_numeric(buffer) < 0){
                result[0] = -1;
                return;
            }

            // Record results
            result[0] = buffer[i + 1] != '>' ? REDIRECT_OUTPUT : APPEND_OUTPUT;
            result[1] = buffer[i + 1] != '>' ? (i + 1) : (i + 2);
            result[2] = atoi(buffer);
            return;
        }
    }

    // We haven't found the redirection
    result[0] = -1;
}


void load_command(char **command, container *heap){
    // Make redirection invalid
    heap->redirect_info->type = -1;

    // Copy the contents into the params one by one
    char **params = heap->params;
    int i = 0;
    while (command[i] != NULL){
        // Check for redirections
        int dummy[4] = {-1, -1, -1, -1};
        get_redirect_info(command[i], dummy);
        if (dummy[0] > 0){
            dummy[3] = i;
            set_redirect_info(dummy, heap);
        }

        if (params[i] != NULL) free(params[i]);

        // Copy the parameters in params
        params[i] = strdup(command[i]);
        if (params[i] == NULL){
            // We have to free up all memory
            free_heap(heap);
            exit(-1);
        }

        i += 1;
    }

    // Mark the end of command
    if (params[i] != NULL) free(params[i]);
    params[i] = NULL;
}

void tokenize_string(char *buffer, container *heap){
    // Make redirection invalid
    heap->redirect_info->type = -1;
    char **params = heap->params;    
    
    int i = 0;
    char *token = strtok(buffer, " ");
    while (token != NULL){
        // Check for redirections
        int dummy[4] = {-1, -1, -1, -1};
        get_redirect_info(token, dummy);
        // printf("%d %d %d %d\n", dummy[0], dummy[1], dummy[2], dummy[3]);

        if (dummy[0] > 0){
            dummy[3] = i;
            set_redirect_info(dummy, heap);
        }

        // Copy the token str into params
        char *duplicate = strdup(token);
        if (duplicate == NULL){
            free_heap(heap);
            exit(-1);
        }

        // Free up previous contents and assign
        if (params[i] != NULL) free(params[i]);
        params[i] = duplicate;

        // Advanced pointers
        i +=1;
        token = strtok(NULL, " ");
    }

    // Mark the end of the string
    if (params[i] != NULL) free(params[i]);
    params[i] = NULL;
}

void transform_params(container *heap){
    char **params = heap->params;

    // Go through each param and change it
    int i = 0;
    while (params[i] != NULL){
        if (params[i][0] == '$'){
            // We do variable substitution
            char *key = params[i] + 1;
            char *value = get_value(key, heap);

            if (value == NULL){
                params[i][0] = '\0';
            }
            else{
                // Copy value into the params
                char *dummy = strdup(value);
                if (dummy == NULL){
                    free_heap(heap);
                    exit(-1);
                }
                free(params[i]);
                params[i] = dummy;
            }
        }
        i += 1;
    }
}

void record_history(container *heap){
    // Compare the last command in history with current command
    char **command = heap->params;
    node *last_command = heap->history;
    if (last_command == NULL || compare_str_arrays(command, last_command->params) != 0){
        // Add new entry in history
        node *new_command = malloc(sizeof(node));
        if (new_command == NULL){
            free_heap(heap);
            exit(-1);
        }

        // Create an array of char * for new command
        if ((new_command->params = malloc(sizeof(char *) * PARAMS_COUNT)) == NULL){
            free(new_command);
            free_heap(heap);
            exit(-1);
        }

        // Copy all entries in command step by step
        int i = 0;
        while (command[i] != NULL){
            if ((new_command->params[i] = strdup(command[i])) == NULL){
                // Clean up previous allocs
                for (int j = 0; j < i; j ++){
                    free(new_command->params[j]);
                }
                free(new_command->params);
                free(new_command);
                free_heap(heap);
                exit(-1);
            }
            i += 1;
        }

        // Mark the end of the command
        new_command->params[i] = NULL;

        // Make new command as first entry in the table
        new_command->next = last_command;
        heap->history = new_command;

        heap->history_len += 1;

        // Check if we have overcapacity and remove the last command
        if (heap->history_len > heap->history_capacity){
            node *head = heap->history;
            for (int i = 0; i < heap->history_capacity - 1; i ++){
                head = head->next;
            }
            // Delete the last command
            node *dummy = head->next;
            free_str_array(dummy->params);
            free(dummy);
            // Set correct state values
            head->next = NULL;
            heap->history_len = heap->history_capacity;
        }
    }
    // Otherwise don't add this command
}

int builtin(container *heap){
    char *command_name = heap->params[0];
    if (!strcmp(command_name, "exit")) return 1;
    if (!strcmp(command_name, "cd")) return 2;
    if (!strcmp(command_name, "export")) return 3;
    if (!strcmp(command_name, "local")) return 4;
    if (!strcmp(command_name, "vars")) return 5;
    if (!strcmp(command_name, "history")) return 6;
    if (!strcmp(command_name, "ls")) return 7;

    return -1;
}

void execute_builtin(int command, container *heap){
    if (command == 1) my_exit(heap);
    if (command == 2) my_cd(heap);
    if (command == 3) my_export(heap);
    if (command == 4) my_local(heap);
    if (command == 5) my_vars(heap);
    if (command == 6) my_history(heap);
    if (command == 7) my_ls(heap);
}

void execute_command(container *heap){
    char **params = heap->params;

    // Check if user has already provided path to executable
    if (access(params[0], X_OK) == 0){
        // User provided correct path to the executable
        execv(params[0], params);

        // If execv fails return error code
        exit(errno);
    }

    // Get the PATH environment variable
    char *path_env = getenv("PATH");
    if (path_env == NULL){
        exit(-1);
    }

    // Duplicate path to do strtok
    char duplicate[BUFFER_SIZE];
    strcpy(duplicate, path_env);

    // Tokenize path
    char *token = strtok(duplicate, ":");
    while (token != NULL){
        // Allocate space for the full path
        char full_path[BUFFER_SIZE];
        snprintf(full_path, sizeof(full_path), "%s/%s", token, params[0]);

        // Check if the command exists and is executable
        if (access(full_path, X_OK) == 0){
            // Execute the command
            execv(full_path, params);

            // If execv fails, return errno
            exit(errno);
        }

        // Move to another token
        token = strtok(NULL, ":");
    }

    // Command wasn't found
    exit(-1);
}

void fork_and_execute_helper(container *heap){
    // Do fork and execv
    int pid = fork();
    if (pid < 0){
        free_heap(heap);
        exit(-1);
    }
    else if (pid == 0){
        // Child process: execute the command
        execute_command(heap);
    }
    else{
        // Parent process: wait for the child process to finish
        int status;
        waitpid(pid, &status, 0);

        if (WIFEXITED(status)){
            int exit_status = WEXITSTATUS(status);
            heap->error_code = exit_status;
        }
    }
}

void fork_and_execute(container *heap){
    wrapper(fork_and_execute_helper, heap);
}

int main(int argc, char **argv){
    FILE *file_src;
    bool interactive_mode = true;
    // Check number of arguments
    if (argc > 2){
        return -1;
    } 
    else if (argc == 1){
        file_src = stdin;
    }
    else{
        // Try to open the file
        file_src = fopen(argv[1], "r");
        if (file_src == NULL){
            return -1;
        }
        interactive_mode = false;
    }

    // Change PATH env to /bin
    setenv("PATH", "/bin", 1);
    int return_code = 0;

    // Initialize container for data structures and buffer
    container *heap = initialize_heap();
    char buffer[BUFFER_SIZE];
    while (1){
        if (interactive_mode){
            printf("wsh> ");
            fflush(stdout);
        }
        if (fgets(buffer, sizeof(buffer), file_src) == NULL){
            return_code = heap->error_code;
            free_heap(heap);
            return return_code;
        }

        // Check if line is empty or a comment
        if (check_buffer(buffer) < 0){ 
            continue;
        }

        // Remove \n at the end
        char last_char = buffer[strlen(buffer) - 1];
        if (last_char == '\n') buffer[strlen(buffer) - 1] = '\0';

        // Split into tokens and do variable substition
        tokenize_string(buffer, heap);
        transform_params(heap);

        // Execute the command
        int command = builtin(heap);
        if (command < 0){
            record_history(heap);   
            fork_and_execute(heap);
        }
        else{
            execute_builtin(command, heap);
        }
    }
}

void my_exit_helper(container *heap){
    char **params = heap->params;
    if (params[1] == NULL){
        int error_code = heap->error_code;
        free_heap(heap);
        exit(error_code);
    }
    else{
        heap->error_code = -1;
    }
}

void my_exit(container *heap){
    wrapper(my_exit_helper, heap);
}

void my_cd_helper(container *heap){
    // Check params
    char **params = heap->params;
    if (params[1] == NULL || params[2] != NULL){
        heap->error_code = -1;
        return;
    }

    // Call chdir
    if (chdir(heap->params[1]) != 0){
        heap->error_code = -1;
        return;
    }

    // Get the new working directory
    char buffer[BUFFER_SIZE];
    if (getcwd(buffer, sizeof(buffer)) != NULL){
        // Set the environmental variable PWD
        setenv("PWD", buffer, 1);
        heap->error_code = 0;
        return;
    }
    heap->error_code = -1;
}

void my_cd(container *heap){
    wrapper(my_cd_helper, heap);
}

void my_export(container *heap){
    char **params = heap->params;
    // Check number of arguments passed
    if (params[1] == NULL || params[2] != NULL){
        heap->error_code = -1;
        return;
    }

    // Copy the contents of the first argument to buffer
    char buffer[BUFFER_SIZE];
    strcpy(buffer, params[1]);
    
    // Get key and values
    char *token = strtok(buffer, "=");
    if (token == NULL){
        heap->error_code = -1;
        return;
    }

    char *key = strdup(token);
    if (key == NULL){
        free_heap(heap);
        exit(-1);
    }

    token = strtok(NULL, "=");
    char *value;
    if (token == NULL){
        value = malloc(sizeof(char));
        if (value == NULL){
            free_heap(heap);
            free(key);
            exit(-1);
        }
        value[0] = '\0';
    }
    else{
        value = strdup(token);
        if (value == NULL){
            free_heap(heap);
            free(key);
            exit(-1);
        }
    }

    // Modify env variable
    setenv(key, value, 1);
    free(key);
    free(value);
}

void my_local(container *heap) {
    char **params = heap->params;
    // Check number of arguments passed
    if (params[1] == NULL || params[2] != NULL){
        heap->error_code = -1;
        return;
    }

    // Copy the contents of the first argument to buffer
    char buffer[BUFFER_SIZE];
    strcpy(buffer, params[1]);
    
    // Get key and values
    char *token = strtok(buffer, "=");
    if (token == NULL){
        heap->error_code = -1;
        return;
    }
    char *key = strdup(token);
    if (key == NULL){
        free_heap(heap);
        exit(-1);
    }

    // Check if value is a variable
    token = strtok(NULL, "=");
    if (token != NULL && token[0] == '$'){
        token = get_value(token + 1, heap);
    }

    char *value;
    if (token == NULL){
        value = malloc(sizeof(char));
        if (value == NULL){
            free_heap(heap);
            free(key);
            exit(-1);
        }
        value[0] = '\0';
    }
    else{
        value = strdup(token);
        if (value == NULL){
            free_heap(heap);
            free(key);
            exit(-1);
        }
    }
    // Set error code to 0 to indicate success
    heap->error_code = 0;

    // Check if key is present
    pair **shell_vars = heap->shell_vars;
    int len = heap->shell_vars_capacity;
    int index = get_dict_index(key, heap);
    if (index < 0){
        // Find the place inside dict
        for (int i = 0; i < len; i ++){
            if (shell_vars[i] == NULL){
                // Allocate memory
                if ((shell_vars[i] = malloc(sizeof(pair))) == NULL){
                    free(key);
                    free(value);
                    free_heap(heap);
                    exit(-1);
                }
                // Assign pair
                shell_vars[i]->key = key;
                shell_vars[i]->value = value;
                return;
            }
        }

        // We haven't been able to find the spot
        // Allocate more memory
        if ((heap->shell_vars = realloc(shell_vars, sizeof(pair *) * len * 2)) == NULL){
            free(key);
            free(value);
            free_heap(heap);
            exit(-1);
        }

        // Allocate space for new pair
        shell_vars = heap->shell_vars;
        if ((shell_vars[len] = malloc(sizeof(pair))) == NULL){
            free(key);
            free(value);
            free_heap(heap);
            exit(-1);
        }
        
        // Assign pair
        shell_vars[len]->key = key;
        shell_vars[len]->value = value;

        // Increase capacity
        heap->shell_vars_capacity = len * 2;
    }
    else{
        // Free memory
        free(shell_vars[index]->key);
        free(shell_vars[index]->value);
        
        // Assign new pair values
        shell_vars[index]->key = key;
        shell_vars[index]->value = value;
    }
}

void my_vars_helper(container *heap){
    // Check number of arguments passed for this
    if (heap->params[1] != NULL){
        heap->error_code = -1;
        return;
    }
    heap->error_code = 0;

    // Print out vars
    pair **shell_vars = heap->shell_vars;
    int len = heap->shell_vars_capacity;

    for (int i = 0; i < len; i ++){
        if (shell_vars[i] == NULL) continue;

        char *key = shell_vars[i]->key;
        char *value = shell_vars[i]->value;
        printf("%s=%s\n", key, value);
    }
}

void my_vars(container *heap){
    wrapper(my_vars_helper, heap);
}

void my_history_helper(container *heap){
    char **params = heap->params;
    heap->error_code = 0;
    if (params[1] == NULL){
        // Display all commands in history
        node *head = heap->history;
        int len = heap->history_capacity;
        for (int i = 0; i < len; i ++){
            if (head == NULL) break;
            printf("%d) ", (i + 1));

            // Print out the command
            char **command = head->params;
            int j = 0;
            while (command[j] != NULL){
                if (command[j + 1] == NULL){
                    printf("%s\n", command[j]);
                }
                else{
                    printf("%s ", command[j]);
                }
                j += 1;
            }

            // Advance the pointer
            head = head->next;
        }
    }
    // Execute n'th command from history
    else if (params[2] == NULL){
        // Check if the first argument is number
        if (is_numeric(params[1]) != 0){
            heap->error_code = -1;
            return; //args[1] is not a valid number
        }
        int num = atoi(params[1]);

        // Check if it is valid number
        if (num >= 1 && num <= heap->history_len){
            // Find this param in history
            num -= 1;
            node *head = heap->history;
            for (int i = 0; i < num; i ++){
                if (head == NULL) break;
                head = head->next;
            }

            // There is an entry for this command
            // Copy the contents of this command to params
            load_command(head->params, heap);
            // Execute this command
            fork_and_execute(heap);
        }
        else{
            heap->error_code = -1;
        }
    }
    else if (params[3] == NULL){
        // Check arguments 
        if (strcmp(params[1], "set") != 0 || is_numeric(params[2]) != 0){
            heap->error_code = -1;
            return;
        }

        // Set the new capacity if it is more than 0
        int num = atoi(params[2]);
        if (num == 0){
            heap->error_code = -1;
            return;
        }
        heap->history_capacity = num;

        // Free commands that are out of bounds
        if (heap->history_len > heap->history_capacity){
            node *head = heap->history;
            for (int i = 0; i < heap->history_capacity - 1; i ++){
                head = head->next;
            }
            node *dummy = head->next;
            while (dummy != NULL){
                free_str_array(dummy->params);
                node *temp = dummy->next;
                free(dummy);
                dummy = temp;
            }
            head->next = NULL;
            heap->history_len = heap->history_capacity;
        }
    }
    else{
        heap->error_code = -1;
    }
}

void my_history(container *heap){
    wrapper(my_history_helper, heap);
}

int my_compare(const void *a, const void *b){
    return strcmp(*(char **)a, *(char **)b);
}

void my_ls_helper(container *heap){
    if (heap->params[1] != NULL){
        heap->error_code = -1;
        return;
    }

    // Find the path to current working directory
    char *pwd = getenv("PWD");
    DIR *dir = opendir(pwd); 
    // Sort names
    char *arr[BUFFER_SIZE];

    int i = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL){
        // Don't include hidden files
        if (entry->d_name[0] != '.'){
            arr[i] = entry->d_name;
            i += 1;
        }
    }
    if (i == 0) return;
    qsort(arr, i, sizeof(const char *), my_compare);
    
    for (int j = 0; j < i; j ++){
        printf("%s\n", arr[j]);
    }
    // Close the directory
    closedir(dir);
}

void my_ls(container *heap){
    wrapper(my_ls_helper, heap);
}
