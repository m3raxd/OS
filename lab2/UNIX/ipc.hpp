#pragma once
#include "solver.hpp"
#include <cerrno>
#include <sys/ipc.h>
#include <sys/msg.h>

// Первый элемент сообщения System V задаёт его тип.
struct Message { long type; Job job; };

inline bool send_message(int queue, const Message &m) {
    int r;
    do { r = msgsnd(queue, &m, sizeof(m.job), 0); } while (r < 0 && errno == EINTR);
    if (r < 0) { std::perror("msgsnd"); return false; }
    return true;
}

inline bool receive_message(int queue, Message &m, long type) {
    ssize_t r;
    do { r = msgrcv(queue, &m, sizeof(m.job), type, 0); } while (r < 0 && errno == EINTR);
    if (r < 0) { std::perror("msgrcv"); return false; }
    return true;
}
