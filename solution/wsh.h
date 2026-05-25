/*
 * Structure to store redirect information
*/
typedef struct redirect_container{
    int type;
    int file_index;
    int file_descriptor;
    int token_index;
}redirect_container;

/*
 * Structure to store pair of shell variable name and its value
*/
typedef struct pair{
    char *key;
    char *value;
}pair;

/*
 * Structure to store node to implement stack for history 
*/
typedef struct node{
    char **params;
    struct node *next;
}node;

/*
 * Represents the state of the program. Stores parameters of the command to be executed,
 * redirection information, dictionary of shell variables, and history
*/
typedef struct container{
    char **params;
    redirect_container *redirect_info; 

    pair **shell_vars;
    node *history;

    int shell_vars_capacity;
    int history_capacity;
    int history_len;
    int error_code;
}container;

// Heap management functions

/**
 * @brief Initializes all main data structures needed for program running
 *
 * @return Pointer to the heap allocated structure 
*/
container *initialize_heap();

/**
 * @brief Frees heap allocated memory for array of strings
 * 
 * @param arr Array of strings to free
*/
void free_str_array(char **arr);

/**
 * @brief Frees all allocated memory for running program on exit
 *
 * @param heap The state of the program
*/
void free_heap(container *heap);

// Builtin commands

/**
 * @brief Changes directory given user input
 * 
 * @param heap The state of the program
*/
void my_cd(container *heap);

/**
 * @brief Exits the program by typing 'exit' with no parameters
 * 
 * @param heap The state of the program
*/
void my_exit(container *heap);

/**
 * @brief Creates a new environmental variable
 *
 * @param heap The state of the program
*/
void my_export(container *heap);

/**
 * @brief Creates new shell local variable
 * 
 * @param heap The state of the program
*/
void my_local(container *heap);

/**
 * @brief Displays all local variables created in a shell
 * 
 * @param heap The state of the program
*/
void my_vars(container *heap);

/**
 * @brief Stores commands in history with an option to execute previous command
 *
 * @param heap The state of the program
*/
void my_history(container *heap);

/**
 * @brief Lists all files in the current working directory in alphabetical order
 * 
 * @param heap The state of the program
*/
void my_ls(container *heap);


// Command execution

/**
 * @brief Applies redirection, executes main function, and restores file descriptors back
 * 
 * @param function_ptr Pointer to the function that we want to execute
 * @param heap The state of the program
*/
void wrapper(void (*function_ptr)(container*), container *heap);

/**
 * @brief Sets redirection information and records it in the state of the program
 * 
 * @param result An array of ints storing information about redirection
 * @param heap The state of the program
*/
void set_redirect_info(int *result, container *heap);

/**
 * @brief Sets the redirection information provided a string
 *
 * @param str The string that may contain redirection
 * @param result The array of ints to store redirection info
*/
void get_redirect_info(char *str, int *result);

/**
 * @brief Loads command into the state of the program
 * 
 * @param command The array of strings containing parameters of the command to execute
 * @param heap The state of the program
*/
void load_command(char **command, container *heap);

/**
 * @brief Splits buffer into parameters and loads command into the state of the program
 *
 * @param buffer The buffer storing contents of the command line
 * @param heap The state of the program
*/
void tokenize_string(char *buffer, container *heap);

/**
 * @brief Makes substitutions in parameters 
 *
 * @param heap The state of the program
*/
void transform_params(container *heap);

/**
 * @brief Records not built in command to history
 * 
 * @param heap The state of the program
*/
void record_history(container *heap);

/**
 * @brief Identifies if the command is built in or not
 * 
 * @param heap The state of the program
 *
 * @return The number of builtin command or -1 if it is not builtin 
*/
int builtin(container *heap);

/**
 * @brief Executes builtin command
 * 
 * @param command number of builtin command
 * @param heap The state of the program
*/
void execute_builtin(int command, container *heap);

/**
 * @brief Executes not builtin command
 *
 * @param heap The state of the program
*/
void execute_command(container *heap);

/**
 * @brief Creates a new process with fork, executes command in the child process, sets error codes.
 *
 * @param heap The state of the program
*/
void fork_and_execute(container *heap);

// Utilities

/**
 * @brief Gets the index of the pair that has the name of the local shell variable
 * 
 * @param key The name of the local variable
 * @param heap The state of the program
 * 
 * @return the index of the pair which has the same name for key or -1 if not present
*/
int get_dict_index(char *key, container *heap);

/**
 * @brief Compares two arrays of strings for equality
 *
 * @param arr1 The first array of strings
 * @param arr2 The second array of strings

 * @return 0 if identical and -1 if not 
*/
int compare_str_arrays(char **arr1, char **arr2);

/**
 * @brief Checks if the string is number
 *
 * @param str The string to check
 *
 * @return 0 if it is a numerical string or -1 if not
*/
int is_numeric(char *str);

/**
 * @brief Checks if the buffer parsed is valid (not a comment line, not blank)
 *
 * @param buffer The value from command line
 * 
 * @return 0 if it is a valid command line and -1 if not
*/
int check_buffer(char *buffer);

/**
 * @brief Checks if variable is present in either envs or local shell variables
 *
 * @param key The name of the variable
 * 
 * @return value to substitute or NULL if this name is not present anywhere
*/
char *get_value(char *key, container *heap);

// Size related macros
#define BUFFER_SIZE 1024
#define PARAMS_COUNT 128
#define SHELL_VARS_CAPACITY 16
#define HISTORY_CAPACITY 5

// Redirection related macros
#define REDIRECT_INPUT 1
#define REDIRECT_OUTPUT 2
#define APPEND_OUTPUT 3
#define REDIRECT_OUTPUT_ERROR 4
#define APPEND_OUTPUT_ERROR 5
