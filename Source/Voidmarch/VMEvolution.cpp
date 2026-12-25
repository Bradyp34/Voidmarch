#include "VMEvolution.h"
#include "VMGame.h"
#include "VMFollow.h"

namespace VMEvolution
{
bool Valid(const FVMKit& K)
{
    if(K.Path<INDEX_NONE || K.Path>1 || K.Rank<0 || K.Rank>3) return false;
    // A pre-evolution save may already have a rank 2 or 3 path.
    return K.Evolution==0 || ((K.Evolution==1 || K.Evolution==2) &&
        K.Rank>=2 && VMFollow::IdFor(K)!=INDEX_NONE);
}

int32 Choice(const FVMKit& K)
{
    return Valid(K)?K.Evolution:0;
}
}
