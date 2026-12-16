#include "process_executor.h"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

std::string readLogFile(const std::string& path) {
  if (path.empty()) return "";
  std::ifstream file(path.c_str(), std::ios::binary);
  if (!file) return "";
  return std::string((std::istreambuf_iterator<char>(file)),
                     std::istreambuf_iterator<char>());
}

}  // namespace

#ifdef _WIN32

namespace {

std::string quoteWindowsArgument(const std::string& argument) {
  if (!argument.empty() && argument.find_first_of(" \t\n\v\"") ==
                               std::string::npos) {
    return argument;
  }
  std::string result;
  result.push_back('"');
  std::size_t backslashes = 0;
  for (std::size_t i = 0; i < argument.size(); i++) {
    char c = argument[i];
    if (c == '\\') {
      backslashes++;
    } else if (c == '"') {
      result.append(backslashes * 2 + 1, '\\');
      result.push_back('"');
      backslashes = 0;
    } else {
      if (backslashes > 0) {
        result.append(backslashes, '\\');
        backslashes = 0;
      }
      result.push_back(c);
    }
  }
  if (backslashes > 0) result.append(backslashes * 2, '\\');
  result.push_back('"');
  return result;
}

std::string buildWindowsCommandLine(const std::vector<std::string>& argv) {
  std::string line;
  for (std::size_t i = 0; i < argv.size(); i++) {
    if (i) line.push_back(' ');
    line += quoteWindowsArgument(argv[i]);
  }
  return line;
}

}  // namespace

ProcessResult SystemProcessExecutor::run(
    const ProcessRequest& request,
    const std::shared_ptr<CancellationToken>& cancellation) const {
  ProcessResult result;
  if (request.argv.empty()) {
    result.error = "Empty command";
    return result;
  }
  if (request.logPath.empty()) {
    result.error = "Process log path is required";
    return result;
  }

  SECURITY_ATTRIBUTES attributes;
  attributes.nLength = sizeof(attributes);
  attributes.lpSecurityDescriptor = NULL;
  attributes.bInheritHandle = TRUE;
  HANDLE logHandle = CreateFileA(
      request.logPath.c_str(), GENERIC_WRITE | GENERIC_READ,
      FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes, CREATE_ALWAYS,
      FILE_ATTRIBUTE_NORMAL, NULL);
  if (logHandle == INVALID_HANDLE_VALUE) {
    result.error = "Cannot create process log file";
    return result;
  }
  HANDLE inputHandle = CreateFileA(
      "NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &attributes,
      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (inputHandle == INVALID_HANDLE_VALUE) inputHandle = NULL;

  STARTUPINFOA startup;
  ZeroMemory(&startup, sizeof(startup));
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
  startup.wShowWindow = SW_HIDE;
  startup.hStdInput = inputHandle;
  startup.hStdOutput = logHandle;
  startup.hStdError = logHandle;

  PROCESS_INFORMATION process;
  ZeroMemory(&process, sizeof(process));
  std::string commandLine = buildWindowsCommandLine(request.argv);
  std::vector<char> mutableCommand(commandLine.begin(), commandLine.end());
  mutableCommand.push_back('\0');
  const char* workingDirectory =
      request.workingDirectory.empty() ? NULL
                                       : request.workingDirectory.c_str();

  BOOL created = CreateProcessA(
      NULL, &mutableCommand[0], NULL, NULL, TRUE, CREATE_SUSPENDED |
      CREATE_NEW_PROCESS_GROUP, NULL, workingDirectory, &startup, &process);
  CloseHandle(logHandle);
  if (inputHandle) CloseHandle(inputHandle);
  if (!created) {
    result.error = "Cannot launch process (error " +
                   std::to_string(static_cast<unsigned long>(GetLastError())) +
                   ")";
    return result;
  }

  HANDLE job = CreateJobObjectA(NULL, NULL);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits;
    ZeroMemory(&limits, sizeof(limits));
    limits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits,
                            sizeof(limits));
    AssignProcessToJobObject(job, process.hProcess);
  }
  ResumeThread(process.hThread);

  result.started = true;
  int timeoutSeconds = request.timeoutSeconds > 0 ? request.timeoutSeconds : 120;
  std::chrono::steady_clock::time_point deadline =
      std::chrono::steady_clock::now() +
      std::chrono::seconds(timeoutSeconds);
  while (true) {
    if (cancellation && cancellation->isCancelled()) {
      result.cancelled = true;
      break;
    }
    if (std::chrono::steady_clock::now() >= deadline) {
      result.timedOut = true;
      break;
    }
    DWORD wait = WaitForSingleObject(process.hProcess, 10);
    if (wait == WAIT_OBJECT_0) break;
  }

  if (result.cancelled || result.timedOut) {
    if (job) {
      TerminateJobObject(job, 1);
    } else {
      TerminateProcess(process.hProcess, 1);
    }
    WaitForSingleObject(process.hProcess, INFINITE);
  }

  DWORD exitCode = 0;
  if (GetExitCodeProcess(process.hProcess, &exitCode)) {
    result.exitCode = static_cast<int>(exitCode);
  }
  if (job) CloseHandle(job);
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  result.logText = readLogFile(request.logPath);
  return result;
}

#else

namespace {

void terminateProcessGroup(pid_t pid) {
  kill(-pid, SIGTERM);
  bool exited = false;
  for (int i = 0; i < 50; i++) {
    int status = 0;
    pid_t waited = waitpid(pid, &status, WNOHANG);
    if (waited == pid) {
      exited = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  if (!exited) {
    kill(-pid, SIGKILL);
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
  }
}

int exitCodeFromStatus(int status) {
  if (WIFEXITED(status)) return WEXITSTATUS(status);
  if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
  return -1;
}

}  // namespace

ProcessResult SystemProcessExecutor::run(
    const ProcessRequest& request,
    const std::shared_ptr<CancellationToken>& cancellation) const {
  ProcessResult result;
  if (request.argv.empty()) {
    result.error = "Empty command";
    return result;
  }
  if (request.logPath.empty()) {
    result.error = "Process log path is required";
    return result;
  }

  int logFd = open(request.logPath.c_str(),
                   O_CREAT | O_WRONLY | O_TRUNC, 0600);
  if (logFd < 0) {
    result.error = std::string("Cannot open process log file: ") +
                   std::strerror(errno);
    return result;
  }
  int nullFd = open("/dev/null", O_RDONLY);
  int errorPipe[2];
  if (pipe(errorPipe) != 0) {
    close(logFd);
    if (nullFd >= 0) close(nullFd);
    result.error = std::string("Cannot create process pipe: ") +
                   std::strerror(errno);
    return result;
  }

  std::vector<char*> argv;
  argv.reserve(request.argv.size() + 1);
  for (std::size_t i = 0; i < request.argv.size(); i++) {
    argv.push_back(const_cast<char*>(request.argv[i].c_str()));
  }
  argv.push_back(nullptr);
  char** argvData = argv.data();
  const char* workingDirectory =
      request.workingDirectory.empty() ? nullptr
                                       : request.workingDirectory.c_str();

  struct sigaction defaultAction;
  defaultAction.sa_handler = SIG_DFL;
  sigemptyset(&defaultAction.sa_mask);
  defaultAction.sa_flags = 0;
  sigset_t emptyMask;
  sigemptyset(&emptyMask);
  const int inheritedSignals[] = {SIGABRT, SIGFPE,  SIGILL,
                                  SIGINT,  SIGSEGV, SIGTERM};
  const std::size_t inheritedSignalCount =
      sizeof(inheritedSignals) / sizeof(inheritedSignals[0]);
  sigset_t blockedSignals;
  sigemptyset(&blockedSignals);
  for (std::size_t i = 0; i < inheritedSignalCount; i++) {
    sigaddset(&blockedSignals, inheritedSignals[i]);
  }
  sigset_t previousMask;
  (void)sigprocmask(SIG_BLOCK, &blockedSignals, &previousMask);

  pid_t pid = fork();
  if (pid < 0) {
    (void)sigprocmask(SIG_SETMASK, &previousMask, nullptr);
    close(logFd);
    if (nullFd >= 0) close(nullFd);
    close(errorPipe[0]);
    close(errorPipe[1]);
    result.error = std::string("Cannot fork process: ") +
                   std::strerror(errno);
    return result;
  }

  if (pid == 0) {
    for (std::size_t i = 0; i < inheritedSignalCount; i++) {
      (void)sigaction(inheritedSignals[i], &defaultAction, nullptr);
    }
    (void)sigprocmask(SIG_SETMASK, &emptyMask, nullptr);

    close(errorPipe[0]);
    setpgid(0, 0);
    if (nullFd >= 0) {
      dup2(nullFd, STDIN_FILENO);
      close(nullFd);
    }
    dup2(logFd, STDOUT_FILENO);
    dup2(logFd, STDERR_FILENO);
    close(logFd);
    if (workingDirectory && chdir(workingDirectory) != 0) {
      int saved = errno;
      ssize_t written = write(errorPipe[1], &saved, sizeof(saved));
      (void)written;
      _exit(127);
    }
    execvp(argvData[0], argvData);
    int saved = errno;
    ssize_t written = write(errorPipe[1], &saved, sizeof(saved));
    (void)written;
    _exit(127);
  }

  (void)sigprocmask(SIG_SETMASK, &previousMask, nullptr);
  close(errorPipe[1]);
  close(logFd);
  if (nullFd >= 0) close(nullFd);
  setpgid(pid, pid);

  int timeoutSeconds = request.timeoutSeconds > 0 ? request.timeoutSeconds : 120;
  std::chrono::steady_clock::time_point deadline =
      std::chrono::steady_clock::now() +
      std::chrono::seconds(timeoutSeconds);
  bool finished = false;
  int status = 0;
  while (!finished) {
    if (cancellation && cancellation->isCancelled()) {
      result.cancelled = true;
      break;
    }
    if (std::chrono::steady_clock::now() >= deadline) {
      result.timedOut = true;
      break;
    }
    pid_t waited = waitpid(pid, &status, WNOHANG);
    if (waited == pid) {
      finished = true;
      break;
    }
    if (waited < 0 && errno != EINTR) {
      result.error = std::string("Cannot wait for process: ") +
                     std::strerror(errno);
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }

  if (!finished) {
    terminateProcessGroup(pid);
  } else {
    result.exitCode = exitCodeFromStatus(status);
  }

  int execErrno = 0;
  ssize_t execRead = read(errorPipe[0], &execErrno, sizeof(execErrno));
  close(errorPipe[0]);

  if (execRead == static_cast<ssize_t>(sizeof(execErrno))) {
    result.started = false;
    result.error = std::string("Cannot execute ") + request.argv[0] + ": " +
                   std::strerror(execErrno);
  } else {
    result.started = true;
  }
  result.logText = readLogFile(request.logPath);
  return result;
}

#endif
