#pragma once
#include "../core/Job.h"
#include "../core/Dispatcher.h"

void dummy_handler(const Job& job, Dispatcher::CancelToken cancel);