#pragma once
#include <Arduino.h>
#include "MasterLink.h"
#include "OutputController.h"
#include "KeypadWorkflow.h"
#include "SleepManager.h"

class MasterCommandHandler {
public:
    MasterCommandHandler(MasterLink &link, OutputController &outputs,
                         KeypadWorkflow &workflow, SleepManager &sleepManager);
    void process(const char *command);

private:
    MasterLink &_link;
    OutputController &_outputs;
    KeypadWorkflow &_workflow;
    SleepManager &_sleep;
};
