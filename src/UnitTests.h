#pragma once

// Isolated unit tests for pure logic (catalog, formatting, etc.).
// Complements the integration/snapshot harness: fast, deterministic checks
// against single functions without creating a full audio processor.
int runKlangUnitTests();
