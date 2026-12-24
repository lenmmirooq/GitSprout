$load s ⍝ Load the A+ graphical interface system

⍝ Sample commit action stream:
⍝ 1 = Addition (+1), ¯1 = Deletion (-1), 0 = Modification (0)
actions ← 1 1 1 ¯1 1 0 1 1 ¯1 ¯1 1 1 1

⍝ Compute the cumulative commit trajectory via plus-scan (+\)
⍝ Each addition steps the graph up; each deletion steps it down
commit_curve ← +\ actions

⍝ Define a dependency so the graph updates automatically whenever `actions` changes
net_trajectory: +\ actions

⍝ Helper to append new commit events dynamically (`1` for add, `¯1` for delete)
push_commit{delta}: {
    .actions ← actions , delta
}

⍝ Configure and display the interactive graph window
`net_trajectory is `graph
`net_trajectory has (`title; "Net Commit Additions vs. Deletions";
                    `xlabel; "Commit Sequence";
                    `ylabel; "Net File Delta";
                    `style; `line)

show `net_trajectory
