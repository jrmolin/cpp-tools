#include "cpptools/dag.h"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <fcntl.h>
#include <poll.h>
#include <tuple>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace cpptools {
namespace {

constexpr std::size_t kBufferSize = 4096;

struct Pipe {
  int read = -1;
  int write = -1;
};

bool make_pipe(Pipe* pipe_fds) {
  int fds[2] = {-1, -1};
  if (pipe(fds) < 0) {
    return false;
  }
  pipe_fds->read = fds[0];
  pipe_fds->write = fds[1];
  return true;
}

void close_fd(int* fd) {
  if (*fd >= 0) {
    close(*fd);
    *fd = -1;
  }
}

bool set_nonblocking(int fd) {
  const int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0) {
    return false;
  }
  return fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

void close_parent_fds(Pipe* stdin_pipe, Pipe* stdout_pipe, Pipe* stderr_pipe) {
  close_fd(&stdin_pipe->read);
  close_fd(&stdin_pipe->write);
  close_fd(&stdout_pipe->read);
  close_fd(&stdout_pipe->write);
  close_fd(&stderr_pipe->read);
  close_fd(&stderr_pipe->write);
}

bool read_available(int* fd, std::string* output) {
  char buffer[kBufferSize];
  while (true) {
    const ssize_t bytes_read = read(*fd, buffer, sizeof(buffer));
    if (bytes_read > 0) {
      output->append(buffer, static_cast<std::size_t>(bytes_read));
      continue;
    }
    if (bytes_read == 0) {
      close_fd(fd);
      return true;
    }
    if (errno == EINTR) {
      continue;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK) {
      return true;
    }
    close_fd(fd);
    return false;
  }
}

bool write_available(int* fd,
                     std::string_view input,
                     std::size_t* input_offset) {
  while (*input_offset < input.size()) {
    const std::size_t bytes_remaining = input.size() - *input_offset;
    const std::size_t bytes_to_write = std::min(bytes_remaining, kBufferSize);
    const ssize_t bytes_written =
        write(*fd, input.data() + *input_offset, bytes_to_write);
    if (bytes_written > 0) {
      *input_offset += static_cast<std::size_t>(bytes_written);
      continue;
    }
    if (bytes_written == 0) {
      return true;
    }
    if (errno == EINTR) {
      continue;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK) {
      return true;
    }
    if (errno == EPIPE) {
      close_fd(fd);
      return true;
    }
    close_fd(fd);
    return false;
  }

  close_fd(fd);
  return true;
}

int wait_for_exit_code(pid_t pid) {
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno != EINTR) {
      return -1;
    }
  }

  if (WIFEXITED(status)) {
    return WEXITSTATUS(status);
  }
  if (WIFSIGNALED(status)) {
    return 128 + WTERMSIG(status);
  }
  return -1;
}

}  // namespace

ExecutionResult ExecutableNode::execute() const {
  return execute(std::string_view());
}

ExecutionResult ExecutableNode::execute(std::string_view stdin_data) const {
  ExecutionResult result;
  Pipe stdin_pipe;
  Pipe stdout_pipe;
  Pipe stderr_pipe;
  if (!make_pipe(&stdin_pipe) || !make_pipe(&stdout_pipe) ||
      !make_pipe(&stderr_pipe)) {
    close_parent_fds(&stdin_pipe, &stdout_pipe, &stderr_pipe);
    return result;
  }

  const std::string& argv0 = name.empty() ? execution_path : name;
  std::vector<char*> argv;
  argv.reserve(arguments.size() + 2);
  argv.push_back(const_cast<char*>(argv0.c_str()));
  for (const std::string& argument : arguments) {
    argv.push_back(const_cast<char*>(argument.c_str()));
  }
  argv.push_back(nullptr);

  const pid_t pid = fork();
  if (pid < 0) {
    close_parent_fds(&stdin_pipe, &stdout_pipe, &stderr_pipe);
    return result;
  }

  if (pid == 0) {
    close_fd(&stdin_pipe.write);
    close_fd(&stdout_pipe.read);
    close_fd(&stderr_pipe.read);

    if (dup2(stdin_pipe.read, STDIN_FILENO) < 0 ||
        dup2(stdout_pipe.write, STDOUT_FILENO) < 0 ||
        dup2(stderr_pipe.write, STDERR_FILENO) < 0) {
      _exit(127);
    }

    close_fd(&stdin_pipe.read);
    close_fd(&stdout_pipe.write);
    close_fd(&stderr_pipe.write);

    execv(execution_path.c_str(), argv.data());
    _exit(127);
  }

  close_fd(&stdin_pipe.read);
  close_fd(&stdout_pipe.write);
  close_fd(&stderr_pipe.write);

  if (!set_nonblocking(stdin_pipe.write) ||
      !set_nonblocking(stdout_pipe.read) ||
      !set_nonblocking(stderr_pipe.read)) {
    close_parent_fds(&stdin_pipe, &stdout_pipe, &stderr_pipe);
    result.exit_code = wait_for_exit_code(pid);
    return result;
  }

  std::size_t stdin_offset = 0;
  bool io_ok = true;
  while (stdin_pipe.write >= 0 || stdout_pipe.read >= 0 ||
         stderr_pipe.read >= 0) {
    if (stdin_pipe.write >= 0 && stdin_offset == stdin_data.size()) {
      close_fd(&stdin_pipe.write);
    }

    std::vector<pollfd> fds;
    if (stdin_pipe.write >= 0) {
      fds.push_back({stdin_pipe.write, POLLOUT, 0});
    }
    if (stdout_pipe.read >= 0) {
      fds.push_back({stdout_pipe.read, POLLIN, 0});
    }
    if (stderr_pipe.read >= 0) {
      fds.push_back({stderr_pipe.read, POLLIN, 0});
    }
    if (fds.empty()) {
      break;
    }

    const int poll_result =
        poll(fds.data(), static_cast<nfds_t>(fds.size()), -1);
    if (poll_result < 0) {
      if (errno == EINTR) {
        continue;
      }
      io_ok = false;
      break;
    }

    for (const pollfd& fd : fds) {
      if (fd.revents == 0) {
        continue;
      }
      if (fd.fd == stdin_pipe.write) {
        io_ok = write_available(&stdin_pipe.write, stdin_data,
                                &stdin_offset) &&
                io_ok;
      } else if (fd.fd == stdout_pipe.read) {
        io_ok = read_available(&stdout_pipe.read, &result.stdout_data) &&
                io_ok;
      } else if (fd.fd == stderr_pipe.read) {
        io_ok = read_available(&stderr_pipe.read, &result.stderr_data) &&
                io_ok;
      }
    }
  }

  close_parent_fds(&stdin_pipe, &stdout_pipe, &stderr_pipe);
  result.exit_code = io_ok ? wait_for_exit_code(pid) : -1;
  return result;
}

bool ExecutableNode::operator<(const ExecutableNode& other) const {
  return std::tie(name, execution_path, arguments) <
         std::tie(other.name, other.execution_path, other.arguments);
}

bool ExecutableNode::operator==(const ExecutableNode& other) const {
  return name == other.name && execution_path == other.execution_path &&
         arguments == other.arguments;
}

}  // namespace cpptools
