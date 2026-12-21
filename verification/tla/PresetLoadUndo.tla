---------------------------- MODULE PresetLoadUndo ----------------------------
\* Abstract model of KLANG's async preset-load / preset-undo controller
\* (MacroSixEditor::loadPreset / requestHistoryStep and their 40 ms timers).
\*
\* Editor-level state:
\*   generation           = MacroSixEditor::presetLoadGeneration
\*   historyStepPending   = MacroSixEditor::historyStepPending
\*   fadeOutActive        = processor preset fade-out requested (beginPresetFadeOut)
\*   timers               = scheduled callAfterDelay callbacks
\*
\* Undo stack entries are "preset" or "param". A "preset" step is applied
\* through the delayed fade+generation path; a "param" step is undone/redone
\* immediately. A preset selection schedules a "load" timer; a preset history
\* step schedules a "history" timer. Both bump generation when scheduled.
\*
\* The constant StaleHistoryClearsPending selects the candidate fix for the
\* stale-history-timer handling observed in the original code:
\*   FALSE = original code: stale history timer returns before clearing
\*           historyStepPending (leaves pending stuck forever).
\*   TRUE  = fixed code: stale history timer clears its pending flag but does
\*           not touch the newer fade-out.
\*
\* Invariant NoOrphanPending fails with FALSE and passes with TRUE.
\* -----------------------------------------------------------------------------

EXTENDS Naturals, Sequences, FiniteSets

CONSTANT StaleHistoryClearsPending

VARIABLES generation, historyStepPending, fadeOutActive,
          undoStack, redoStack, timers

vars == <<generation, historyStepPending, fadeOutActive,
          undoStack, redoStack, timers>>

Timer == [kind : {"load", "history"}, gen : Nat, redo : BOOLEAN]

\* Stack helpers. TLA+ sequences are 1-indexed.
Last(s) == s[Len(s)]
Pop(s) == SubSeq(s, 1, Len(s) - 1)

CanUndoPreset ==
    /\ undoStack /= <<>>
    /\ Last(undoStack) = "preset"

CanRedoPreset ==
    /\ redoStack /= <<>>
    /\ Last(redoStack) = "preset"

CanUndoParam ==
    /\ undoStack /= <<>>
    /\ Last(undoStack) = "param"

CanRedoParam ==
    /\ redoStack /= <<>>
    /\ Last(redoStack) = "param"

Init ==
    /\ generation = 0
    /\ historyStepPending = FALSE
    /\ fadeOutActive = FALSE
    /\ undoStack = <<"preset">>
    /\ redoStack = <<>>
    /\ timers = {}

\* User picks a preset: starts a 40 ms fade-out and schedules the load timer.
PresetSelect ==
    /\ generation' = generation + 1
    /\ fadeOutActive' = TRUE
    /\ timers' = timers \cup
                 {[kind |-> "load", gen |-> generation + 1, redo |-> FALSE]}
    /\ UNCHANGED <<historyStepPending, undoStack, redoStack>>

\* User requests Undo/Redo on a preset step: like a load it uses the short
\* fade and bumps presetLoadGeneration, and it sets historyStepPending.
HistoryRequest ==
    /\ ~historyStepPending
    /\ \/ (CanUndoPreset
           /\ historyStepPending' = TRUE
           /\ generation' = generation + 1
           /\ fadeOutActive' = TRUE
           /\ timers' = timers \cup
                        {[kind |-> "history", gen |-> generation + 1,
                          redo |-> FALSE]})
       \/ (CanRedoPreset
           /\ historyStepPending' = TRUE
           /\ generation' = generation + 1
           /\ fadeOutActive' = TRUE
           /\ timers' = timers \cup
                        {[kind |-> "history", gen |-> generation + 1,
                          redo |-> TRUE]})
    /\ UNCHANGED <<undoStack, redoStack>>

\* Parameter steps undo/redo immediately, without fade/generation/pending.
ImmediateUndo ==
    /\ ~historyStepPending
    /\ CanUndoParam
    /\ undoStack' = Pop(undoStack)
    /\ redoStack' = Append(redoStack, Last(undoStack))
    /\ UNCHANGED <<generation, historyStepPending, fadeOutActive, timers>>

ImmediateRedo ==
    /\ ~historyStepPending
    /\ CanRedoParam
    /\ redoStack' = Pop(redoStack)
    /\ undoStack' = Append(undoStack, Last(redoStack))
    /\ UNCHANGED <<generation, historyStepPending, fadeOutActive, timers>>

\* Timer callback for loadPreset. Stale generation: nothing happens.
FireLoad(t) ==
    /\ t \in timers
    /\ t.kind = "load"
    /\ timers' = timers \ {t}
    /\ generation' = generation
    /\ historyStepPending' = historyStepPending
    /\ (IF t.gen = generation
        THEN /\ undoStack' = Append(undoStack, "preset")
             /\ redoStack' = <<>>
             /\ fadeOutActive' = FALSE
        ELSE /\ undoStack' = undoStack
             /\ redoStack' = redoStack
             /\ fadeOutActive' = fadeOutActive)

\* Timer callback for requestHistoryStep's preset undo/redo.
FireHistory(t) ==
    /\ \/ (t \in timers /\ t.kind = "history" /\ t.redo = FALSE)
       \/ (t \in timers /\ t.kind = "history" /\ t.redo = TRUE)
    /\ timers' = timers \ {t}
    /\ generation' = generation
    /\ (IF t.gen = generation
        THEN /\ (IF t.redo = FALSE
                 THEN /\ undoStack' = Pop(undoStack)
                      /\ redoStack' = Append(redoStack, Last(undoStack))
                 ELSE /\ redoStack' = Pop(redoStack)
                      /\ undoStack' = Append(undoStack, Last(redoStack)))
             /\ historyStepPending' = FALSE
             /\ fadeOutActive' = FALSE
        ELSE /\ historyStepPending' =
                    (IF StaleHistoryClearsPending
                     THEN FALSE
                     ELSE historyStepPending)
             /\ undoStack' = undoStack
             /\ redoStack' = redoStack
             /\ fadeOutActive' = fadeOutActive)

Next ==
    \/ PresetSelect
    \/ HistoryRequest
    \/ ImmediateUndo
    \/ ImmediateRedo
    \/ \E t \in timers : FireLoad(t)
    \/ \E t \in timers : FireHistory(t)

\* No pending history request may outlive its timer when only newer work
\* remains: historyStepPending must always be backed by a live history timer.
NoOrphanPending ==
    historyStepPending => \E t \in timers : t.kind = "history"

\* Once every timer has fired, neither a pending flag nor a fade-out may
\* remain active.
DrainedClean ==
    (timers = {}) => (~historyStepPending /\ ~fadeOutActive)

\* Bounded model: a short undo history and generation window suffice to
\* exercise every callback interleaving.
Bounded ==
    /\ generation <= 4
    /\ Len(undoStack) <= 3
    /\ Len(redoStack) <= 3

=============================================================================
