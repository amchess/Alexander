#include "moveconfig.h"

namespace Alexander {
namespace MoveConfig {

// Definizione delle variabili thread-local
thread_local bool useMoveShashinLogic[2] = {false, false};
thread_local bool isStrategical[2]       = {false, false};
thread_local bool isAggressive[2]        = {false, false};
thread_local bool isFortress             = false;
thread_local bool isTactical[2]          = {false, false};
thread_local int  rootSide               = 0;

}  // namespace MoveConfig
}  // namespace Alexander