// LinkDrop - AGPL-3.0 (see LICENSE)
#include <juce_core/juce_core.h>
#include <iostream>

int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTestsInCategory ("LinkDrop");

    int failures = 0, passes = 0;

    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }

    std::cout << "\n" << passes << " checks passed, " << failures << " failed\n";
    return failures == 0 && runner.getNumResults() > 0 ? 0 : 1;
}
