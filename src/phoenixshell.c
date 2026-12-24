///////////////////////////////////////////////////////////////////
// Header Functions
///////////////////////////////////////////////////////////////////

#include <string.h>
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <stdbool.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <errno.h>


///////////////////////////////////////////////////////////////////
// Struct Definitions
///////////////////////////////////////////////////////////////////

struct Process {
	pid_t pid;
	char state;
	char command[100];
	struct Process *next;
};


struct Command {
	char command[100];
	char* arguments[10];
	char operators[4];
	char* input_file;
	char* output_file;
	bool isBackground;
	bool hasPipe;
	int builtIn;
};

struct Process *head = NULL;
pid_t foreground_pgid = 0;
pid_t shell_pgid;

///////////////////////////////////////////////////////////////////
// Process Table Actions
///////////////////////////////////////////////////////////////////

void addProcess(pid_t pid, char state, char *command) {
	struct Process *new = malloc(sizeof(struct Process));
	new->pid = pid;
	new->state = state;
	snprintf(new->command, sizeof(new->command), "%s", command);
	new->next = NULL;
	if (!head) { 
		head = new;
	} 
	else {
		struct Process* temp = head;
		while (temp->next) { temp = temp->next; } 
		temp->next = new;
	}

}

void updateProcess(pid_t pid, char state) {
	struct Process* temp = head;
	while (temp) {
		if (temp->pid == pid) { 
			temp->state = state; 
			return;
		}
		temp = temp->next;
		
	}
}

void removeProcess(pid_t pid) {
	struct Process* current = head;
	struct Process* previous = NULL;

	while (current) {
		if (current->pid == pid) {
			if (!previous) {
				head = current->next;
			} else {
				previous->next = current->next;
			}
			free(current);
			return; 
		} 
		previous = current;
		current = current->next;
	}
}

void moveProcessToEnd(struct Process* process) {
	struct Process* current = head;
	if (!process->next) { return; }

	if (process == current) { head = process->next; }

	else {
		struct Process* previous = head;
		while (previous->next != process) { previous = previous->next; }
		previous->next = process->next;
	}

	struct Process* temp = head;
	while (temp->next) {temp=temp->next;}
	temp->next = process;
	process->next = NULL;
}

void handleProcessStatus(pid_t pid, int status) {

    if (WIFEXITED(status)) {
        //printf("STATUS: PID %d EXITED\n", pid);
        removeProcess(pid);
    }

    else if (WIFSIGNALED(status)) {
        //printf("STATUS: PID %d TERMINATED\n", pid);
        removeProcess(pid);
    }

    else if (WIFSTOPPED(status)) {
        //printf("STATUS: PID %d STOPPED\n", pid);
        updateProcess(pid, 'T');
    }

    else if (WIFCONTINUED(status)) {
        //printf("STATUS: PID %d CONTINUED\n", pid);
        updateProcess(pid, 'R');
    }
}

///////////////////////////////////////////////////////////////////
// Command Processing
///////////////////////////////////////////////////////////////////

void tokenize(char* str, const char* delim, char ** argv) {
	char* current = str;
	int i = 0;

	while (*current !='\0') {
		while (*current != '\0' && strchr(delim,*current)) {
			++current;
		}
		if (*current == '\0') { break; }
		if (*current == '"') {
			++current;
			if (i >= 9) { argv[i] = NULL; return; }
			argv[i]=current;
			++i;

			while (*current != '"' && *current != '\0') {
				++current;
			}

			*current = '\0';
			++current;

			// a normal argument
		} else {
			if (i >= 9) { argv[i] = NULL; return; }
			argv[i] = current;
			++i;

			while (*current != '\0' && !strchr(delim,*current)) { ++current; }
			if (*current != '\0') { *current = '\0'; ++current; }
		}

	} 
	argv[i] = NULL;
}

void processCommand(struct Command* command) {

	// SPLIT OPERATORS
	char operators[4] = { '&', '<', '>', '|' };
	int copy = 0;
	for (int i=0; command->arguments[i]; ++i) {
		int op = 0;

		for (int j=0; j<4; ++j) {
			if (command->arguments[i][0] == operators[j]) {
				if (j==0) { command->isBackground = true; } else
				if (j==1) { command->input_file = command->arguments[i+1]; if (command->arguments[i+1]) ++i; } else
				if (j==2) { command->output_file = command->arguments[i+1]; if (command->arguments[i+1]) ++i; } else
				if (j==3) { 
					command->hasPipe = true; 
					return;
				}
				command->operators[j] = operators[j];
				op = 1;
				break;
			}
		}
		if (!op) {
			command->arguments[copy] = command->arguments[i];
			++copy;
		}	
	}
	command->arguments[copy] = NULL;

	// DETECT BUILT-IN
	char *builtins[6] = {"pwd","cd","jobs","bg","fg","exit"};
	for (int i=0; i<6 && command->arguments[0];++i) {
		if (strcmp(command->arguments[0],builtins[i]) == 0 ) { command->builtIn = i+1; } 
	}


}


///////////////////////////////////////////////////////////////////
// Built-In Commands
///////////////////////////////////////////////////////////////////

void doBuiltIn(struct Command* command) {
	int i = command->builtIn;

	// PWD
	if (i==1) { 
		char cwd[4096]; //can use PATH_MAX with limits.h
		if ( getcwd(cwd,4096) ) { printf("%s\n", cwd); } 
	}
	
	// CD
	else if (i==2) { 
		char* path = command->arguments[1];
		if ( path ) {
			if (chdir(path)) { printf("phoenixshell: No such file or directory\n"); }
		} else { printf("phoenixshell: Expected argument to \"cd\"\n"); }	
	} 

	// JOBS
	else if (i==3) {
		struct Process* temp = head;
		size_t i = 1;
		while (temp) {
			printf("[%zu] %d %c %s", i, temp->pid, temp->state, temp->command);
			temp = temp->next;
			i++;
		}
	}

	// BG
	else if (i==4) {
		struct Process* temp = head;
		if (!command->arguments[1] || !temp) { printf("phoenixshell: bg: job index not found\n") ;return; }
		int index = atoi(command->arguments[1]);
		if (index < 1) { printf("phoenixshell: bg: job index not found\n") ;return; }
		for (int j = 1; j<index; ++j) {
				if (temp->next) { temp = temp->next; } else { printf("phoenixshell: bg: job index not found\n");return;}
			}
		/// printf("You have selected %s", temp->command);
		if (temp->state == 'R') { printf("phoenixshell: bg: job already running\n"); return; }
		kill(-temp->pid,SIGCONT);
		printf("Process %d is sent to background\n",temp->pid);
		moveProcessToEnd(temp);
		
	}

	// FG
	else if (i==5) {
		struct Process* temp = head;
		if (!command->arguments[1] || !temp) { printf("phoenixshell: fg: job index not found\n") ;return; }
		int index = atoi(command->arguments[1]);
		if (index < 1) { printf("phoenixshell: fg: job index not found\n") ;return; }
		for (int j = 1; j<index; ++j) {
				if (temp->next) { temp = temp->next; } else { printf("phoenixshell: fg: job index not found\n");return;}
			}
		/// printf("You have selected %s", temp->command);

		int status;
		sigset_t mask;
		sigset_t oldmask;
		sigemptyset(&mask);
		sigaddset(&mask,SIGCHLD);
		sigprocmask(SIG_BLOCK, &mask, &oldmask);

		foreground_pgid = temp->pid;

		ioctl(STDIN_FILENO,TIOCSPGRP, &foreground_pgid);

		if (temp->state == 'T') { kill(-temp->pid,SIGCONT); }
		printf("Process %d brought to foreground\n",temp->pid);

		
		pid_t result = waitpid(temp->pid,&status, WUNTRACED);

		sigset_t ttou_mask;
		sigset_t ttou_oldmask;
		sigemptyset(&ttou_mask);
		sigaddset(&ttou_mask, SIGTTOU);
		sigprocmask(SIG_BLOCK, &ttou_mask, &ttou_oldmask);

		ioctl(STDIN_FILENO, TIOCSPGRP, &shell_pgid);
		sigprocmask(SIG_SETMASK, &ttou_oldmask, NULL);

		if (result>0) { 
			if (WIFSTOPPED(status) || WIFSIGNALED(status)) {printf("\n");}
			handleProcessStatus(result,status); 
		}
		foreground_pgid = 0;
		sigprocmask(SIG_SETMASK,&oldmask,NULL);
	}

	// EXIT
	else if (i==6) {
		sigset_t mask;
		sigset_t oldmask;
		sigemptyset(&mask);
		sigaddset(&mask,SIGCHLD);
		sigprocmask(SIG_BLOCK, &mask, &oldmask);

		struct Process* temp = head;
		while (temp) {
			struct Process* next = temp->next;
			kill(-temp->pid,SIGTERM);
			if (temp->state == 'T') { kill(-temp->pid, SIGCONT); }
			if ( waitpid(temp->pid, NULL, 0) > 0) { removeProcess(temp->pid); }
			temp = next;		
		}
		sigprocmask(SIG_SETMASK,&oldmask,NULL);
		_exit(0);
	}
}

///////////////////////////////////////////////////////////////////
// Piping
///////////////////////////////////////////////////////////////////

void splitPipe(struct Command* command, struct Command* left, struct Command* right ) {
	bool pipe = false;
	int j=0;
	for (int i=0; command->arguments[i]; ++i,++j) {
		if ( command->arguments[i][0] == '|') {
			pipe = true;
			j=-1; 
			continue;
		}
		if (!pipe) { left->arguments[j] = command->arguments[i]; }
		if (pipe) { right->arguments[j] = command->arguments[i]; }
	}
}

void doPipe(struct Command* left, struct Command* right) {
	int fd[2];
	pipe(fd);

	sigset_t mask;
	sigset_t oldmask;
	sigemptyset(&mask);
	sigaddset(&mask,SIGCHLD);
	sigprocmask(SIG_BLOCK, &mask, &oldmask);
	
	fflush(NULL);
	pid_t leftchild = fork();

	if (leftchild == 0) {
		sigprocmask(SIG_SETMASK,&oldmask,NULL);

		close(fd[0]);
		dup2(fd[1],1);
		close(fd[1]);

		execvp(left->arguments[0], left->arguments);
		perror("phoenixshell: exec");
		_exit(127);
	}
	
	pid_t rightchild = fork();

	if (rightchild == 0) {
		sigprocmask(SIG_SETMASK,&oldmask,NULL);

		close(fd[1]);
		dup2(fd[0],0);
		close(fd[0]);

		execvp(right->arguments[0], right->arguments);
		perror("phoenixshell: exec");
		_exit(127);
	}

	if (leftchild < 0 || rightchild < 0) {
		perror("phoenixshell: fork");
	}

	close(fd[0]);
	close(fd[1]);



	waitpid(leftchild,NULL,0);
	waitpid(rightchild,NULL,0);

	sigprocmask(SIG_SETMASK,&oldmask,NULL);

}

///////////////////////////////////////////////////////////////////
// External Commands
///////////////////////////////////////////////////////////////////

void doExternal(struct Command* command) {
	sigset_t mask;
	sigset_t oldmask;
	sigemptyset(&mask);
	sigaddset(&mask,SIGCHLD);
	sigprocmask(SIG_BLOCK, &mask, &oldmask);

	fflush(NULL);
	pid_t pid = fork();
	if ( pid == 0 ) {
		sigprocmask(SIG_SETMASK,&oldmask,NULL);

		if (command->input_file) {
			int in_desc = open(command->input_file, O_RDONLY);
			dup2(in_desc,0);
			close(in_desc);
		}
		if (command->output_file) {
			int out_desc = open(command->output_file, O_WRONLY | O_CREAT | O_TRUNC, S_IRUSR | S_IWUSR);
			dup2(out_desc,1);
			close(out_desc);
		}

		execvp(command->arguments[0],command->arguments);
		perror("phoenixshell: exec");
		_exit(127);
	}
	else if ( pid > 0 ) {

		int status;
		setpgid(pid,pid);
		addProcess(pid,'R',command->command);

		if ( !command->isBackground ) {
			foreground_pgid = getpgid(pid);

			ioctl(STDIN_FILENO,TIOCSPGRP, &foreground_pgid);

			pid_t result = waitpid(pid, &status, WUNTRACED);

			sigset_t ttou_mask;
			sigset_t ttou_oldmask;
			sigemptyset(&ttou_mask);
			sigaddset(&ttou_mask, SIGTTOU);
			sigprocmask(SIG_BLOCK, &ttou_mask, &ttou_oldmask);

			ioctl(STDIN_FILENO, TIOCSPGRP, &shell_pgid);
			sigprocmask(SIG_SETMASK, &ttou_oldmask, NULL);

			if ( result > 0 ) {
				if (WIFSTOPPED(status) || WIFSIGNALED(status)) {printf("\n");}
				handleProcessStatus(result,status);
			}
			foreground_pgid = 0;

			 
		} else { printf("PID %d is sent to background\n", pid); }
		sigprocmask(SIG_SETMASK,&oldmask,NULL);
	}
	else { printf("Fork Failed!\n"); }
}



///////////////////////////////////////////////////////////////////
// Signal Handler
///////////////////////////////////////////////////////////////////

void signalHandler(int signum) {

	if (signum == SIGTSTP || signum == SIGINT) {
		//printf("\nInterrupting pgid %d\n", foreground_pgid);
		printf("\n");
		if ( foreground_pgid>0 ) { kill(-foreground_pgid, signum); }
		else { printf("phoenixshell$ "); fflush(stdout); }
	} else {
		//printf("SIGCHLD CAUGHT!\n");
		int status;
		pid_t pid;

		while ( (pid = waitpid(-1,&status, WNOHANG | WUNTRACED | WCONTINUED)) > 0 ) {
			//printf("signalhandler has received status for pid %d\n",pid);
			handleProcessStatus(pid,status);
		}
	}
}


	
///////////////////////////////////////////////////////////////////
// Main Function
///////////////////////////////////////////////////////////////////

int main(void) {
	printf("Welcome to Phoenix Shell\n");
	shell_pgid = getpgrp();

	char input[100];

	struct sigaction sa;
	sigemptyset(&sa.sa_mask);
	sa.sa_flags = SA_RESTART;
	sa.sa_handler = signalHandler;
	if (sigaction(SIGCHLD,&sa,NULL) == -1) { printf("can't catch SIGCHLD"); }
	if (sigaction(SIGINT,&sa,NULL) == -1) { printf("can't catch SIGCINT"); } 
	if (sigaction(SIGTSTP,&sa,NULL) == -1) { printf("can't catch SIGTSTP"); }  


	while (1) {

		printf("phoenixshell$ ");
		fflush(stdout);

		if (fgets(input, 100, stdin) == NULL) { break; }
		if (strcmp(input,"\n") == 0) { continue; }

		struct Command command = {0}; 
		snprintf(command.command, sizeof(command.command), "%s", input);
		tokenize(input, " \n", command.arguments);
		processCommand(&command);

		if (command.builtIn) { doBuiltIn(&command); }
		else 
		if (command.hasPipe) {
			struct Command left = {0};
			struct Command right = {0};
			splitPipe(&command, &left, &right);
			processCommand(&left);
			processCommand(&right);
			doPipe(&left,&right);
		}
		else if (command.arguments[0]) { doExternal(&command); }

	}

  return 0;
}
