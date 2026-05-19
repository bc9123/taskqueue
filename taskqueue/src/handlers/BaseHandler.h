#pragma once

class BaseHandler {
public:
  virtual void execute(const Job& job) = 0;
  virtual ~BaseHandler() = default;
};