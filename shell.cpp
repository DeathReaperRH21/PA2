#include <iostream>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include <string>
#include <fcntl.h>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <signal.h>
#include <limits.h>

#include "Tokenizer.h"

#define RED     "\033[1;31m"
#define GREEN   "\033[1;32m"
#define YELLOW  "\033[1;33m"
#define BLUE    "\033[1;34m"
#define WHITE   "\033[1;37m"
#define NC      "\033[0m"

using namespace std;
string sanitizeFilename(const string& raw) {
    size_t end = raw.find_first_of(" ;<>&|");
    return (end != string::npos) ? raw.substr(0, end) : raw;
}
int main() {
    string prev_dir = "";
    for (;;) {
        // Prompt
        char cwd[PATH_MAX];
        getcwd(cwd, sizeof(cwd));
        time_t now = time(0);
        string dt = ctime(&now);
        if (!dt.empty() && dt.length() > 1) {
            dt = dt.substr(0, dt.length() - 1);
        }
        string user = getenv("USER") ? getenv("USER") : "user";
        cout << YELLOW << dt << " " << user << ":" << cwd << "$ " << NC;
        cout.flush();

        // Input
        string input;
        if (!getline(cin, input)) break;
        if (input == "exit") {
            cout << RED << "Now exiting shell..." << endl << "Goodbye" << NC << endl;
            break;
        }

        Tokenizer tknr(input);
        if (tknr.hasError()) continue;

        vector<Command*> commands = tknr.commands;

        if (commands.size() == 1) {
            Command* cmd = commands[0];
            if (cmd->args.empty() || cmd->args[0].find("&&") != string::npos) 
            {
                continue; 
            }
            if (cmd->args[0] == "cd") {
                string target;
                if (cmd->args.size() > 1) {
                    if (cmd->args[1] == "-") {
                        if (!prev_dir.empty()) {
                            target = prev_dir;
                        } else {
                            cerr << "cd: OLDPWD not set" << endl;
                            continue;
                        }
                    } else {
                        target = cmd->args[1];
                    }
                } else {
                    target = getenv("HOME");
                }

                string temp = cwd;
                if (chdir(target.c_str()) != 0) {
                    perror("cd failed");
                } else {
                    prev_dir = temp;
                }
                continue;
            }

            if (cmd->args[0] == "pwd") {
                getcwd(cwd, sizeof(cwd));
                cout << cwd << endl;
                continue;
            }
        }

        // Pipeline execution
        int num_cmds = commands.size();
        int pipefd[2];
        int prev_read_fd = -1;

        for (int i = 0; i < num_cmds; ++i) {
            Command* cmd = commands[i];
            if (cmd->args.empty()) continue;

            if (i < num_cmds - 1) {
                if (pipe(pipefd) < 0) {
                    perror("pipe");
                    continue;
                }
            }

            pid_t pid = fork();
            if (pid == 0) {
                // Child
                if (prev_read_fd != -1) {
                    dup2(prev_read_fd, STDIN_FILENO);
                    close(prev_read_fd);
                }

                if (i < num_cmds - 1) {
                    close(pipefd[0]);
                    dup2(pipefd[1], STDOUT_FILENO);
                    close(pipefd[1]);
                }

bool isFirst = (i == 0);
bool isLast = (i == num_cmds - 1);

// Input redirection only for first command
if (isFirst && cmd->hasInput()) {
    string inFile = sanitizeFilename(cmd->in_file);
    int fd_in = open(inFile.c_str(), O_RDONLY);
    if (fd_in < 0) {
        perror("input file");
        exit(1);
    }
    dup2(fd_in, STDIN_FILENO);
    close(fd_in);
}

// Output redirection only for last command
if (isLast && cmd->hasOutput()) {
    string outFile = sanitizeFilename(cmd->out_file);
    int fd_out = open(outFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd_out < 0) {
        perror("output file");
        exit(1);
    }
    dup2(fd_out, STDOUT_FILENO);
    close(fd_out);
}

vector<char*> args;
for (auto& arg : cmd->args) {
    args.push_back(const_cast<char*>(arg.c_str()));
}
args.push_back(nullptr);


                if (args.empty() || args[0] == nullptr || strlen(args[0]) == 0) {
                    cerr << "Invalid command, skipping" << endl;
                    exit(1);
                }
                execvp(args[0], args.data());
                perror("execvp failed");
                exit(1);
            } else if (pid > 0) {
                // Parent
                if (prev_read_fd != -1) close(prev_read_fd);
                if (i < num_cmds - 1) {
                    close(pipefd[1]);
                    prev_read_fd = pipefd[0];
                }

                if (!cmd->isBackground()) {
                    waitpid(pid, nullptr, 0);
                } else {
                    signal(SIGCHLD, SIG_IGN);
                }
            } else {
                perror("fork failed");
            }
        }
    }

    return 0;
}

