#include "MasterCommandHandler.h"
#include <string.h>

MasterCommandHandler::MasterCommandHandler(MasterLink &link, OutputController &outputs,
                                           KeypadWorkflow &workflow, SleepManager &sleepManager)
    : _link(link), _outputs(outputs), _workflow(workflow), _sleep(sleepManager) {}

void MasterCommandHandler::process(const char *command) {
    if (strncmp(command, "@ACT:", 5) != 0) return;
    const char *action = command + 5;

    if (!strcmp(action, "SLEEP")) { _sleep.enterSleep(); return; }
    if (!strcmp(action, "PAIRED")) { _workflow.setPairingStatus(true); return; }
    if (!strcmp(action, "UNPAIRED")) { _workflow.setPairingStatus(false); return; }
    if (!strcmp(action, "PAIR_RX")) { _workflow.onPairReceived(); return; }
    if (!strcmp(action, "PAIR_INVALID")) { _workflow.onPairInvalid(); return; }
    if (!strcmp(action, "PAIR_ERROR")) { _workflow.onPairError(); return; }
    if (!strcmp(action, "PARCEL_RX")) { _workflow.onParcelReceived(); return; }
    if (!strcmp(action, "REJECT")) { _workflow.onRejected(); return; }
    if (!strcmp(action, "DOOR_NOT_CLOSED")) { _workflow.onDoorNotClosed(); return; }
    if (!strcmp(action, "BUSY")) { _workflow.onBusy(); return; }
    if (!strcmp(action, "ESP_TIMEOUT")) { _workflow.onEspTimeout(); return; }
    if (!strcmp(action, "ESP_ERROR")) { _workflow.onEspError(); return; }

    if (!strcmp(action, "LOCK")) {
        _outputs.setUnlocked(false);
        _link.sendLine("@SLAVE:OK:LOCK");
        return;
    }
    if (!strcmp(action, "UNLOCK")) {
        _outputs.setUnlocked(true);
        _workflow.onAccessGranted();
        _link.sendLine("@SLAVE:OK:UNLOCK");
        return;
    }

    if (!strcmp(action, "R2=HIGH")) { _outputs.setRelay2(true); _link.sendLine("@SLAVE:OK:R2=HIGH"); return; }
    if (!strcmp(action, "R2=LOW")) { _outputs.setRelay2(false); _link.sendLine("@SLAVE:OK:R2=LOW"); return; }
    if (!strcmp(action, "R2=TOGGLE")) {
        _outputs.toggleRelay2();
        _link.sendLine(_outputs.relay2IsHigh() ? "@SLAVE:OK:R2=HIGH" : "@SLAVE:OK:R2=LOW");
        return;
    }
    if (!strcmp(action, "R3=HIGH")) { _outputs.setRelay3(true); _link.sendLine("@SLAVE:OK:R3=HIGH"); return; }
    if (!strcmp(action, "R3=LOW")) { _outputs.setRelay3(false); _link.sendLine("@SLAVE:OK:R3=LOW"); return; }
    if (!strcmp(action, "R3=TOGGLE")) {
        _outputs.toggleRelay3();
        _link.sendLine(_outputs.relay3IsHigh() ? "@SLAVE:OK:R3=HIGH" : "@SLAVE:OK:R3=LOW");
        return;
    }
}
