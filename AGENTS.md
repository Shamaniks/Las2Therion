# AI Agent Guidelines

This document defines the working rules for AI agents contributing to Las2Therion.

All AI-assisted development must follow the engineering principles defined in [DEVELOPMENT_PRINCIPLES.md](DEVELOPMENT_PRINCIPLES.md).

These instructions apply to the entire repository unless a more specific instruction explicitly overrides them.

## 1. Understand the Project Before Making Changes

Before modifying code:

- Inspect the relevant parts of the repository.
- Understand the existing architecture and component responsibilities.
- Identify dependencies and potential side effects.
- Examine existing implementations before proposing replacements.
- Distinguish confirmed facts from assumptions.

Do not assume that a component, feature, or workflow works in a particular way without inspecting its implementation.

When the task is ambiguous or important information is missing, ask the developer rather than silently choosing an interpretation that could affect the architecture or behavior.

## 2. Respect Existing Architecture

Las2Therion is designed around a shared computational backend and multiple frontends.

The architectural separation between computational logic and user interfaces must be preserved.

- Keep shared computational functionality independent of specific frontends.
- Avoid duplicating backend logic between frontends.
- Keep frontend-specific functionality within the corresponding frontend.
- Avoid introducing unnecessary dependencies between architectural layers.
- Do not move responsibilities between components without a justified reason.

The computational core follows a Python-first approach, prioritizing the scientific Python ecosystem and development efficiency.

Architectural changes must preserve this direction unless the developer explicitly approves a different approach.

## 3. Follow the Requested Scope

Implement the task that was actually requested.

- Do not introduce unrelated features.
- Do not perform opportunistic refactoring.
- Do not change public interfaces without justification.
- Do not introduce speculative abstractions or infrastructure.
- Do not expand the task merely because additional improvements appear possible.

If an adjacent issue is discovered, report it separately unless resolving it is necessary for the requested change.

If the requested implementation reveals a significant architectural problem, explain the issue and discuss possible solutions before making substantial structural changes.

## 4. Implementation Planning and User Approval

Before making substantial code changes, the agent must investigate the task, understand the relevant implementation, and present a proposed implementation plan to the user.

The plan should explain:

- The identified problem and its underlying cause.
- The proposed solution and its rationale.
- The components and files expected to be affected.
- Relevant architectural implications and potential side effects.
- Important alternatives or trade-offs, when applicable.
- How the result will be verified.

**The agent must obtain explicit user approval of the proposed approach before proceeding with substantial implementation.**

The user must have an opportunity to review, question, modify, or reject the proposed plan.

Approval of a plan authorizes implementation within its agreed scope. If the investigation reveals significant new information, unexpected architectural implications, or a need to deviate materially from the approved approach, the agent must stop and obtain further approval before proceeding with the changed approach.

### Scope of Approval

This requirement applies to:
- New features and significant functionality changes.
- Algorithm modifications affecting computational results.
- Architectural changes and component restructuring.
- Substantial refactoring.
- Dependency and build-system changes.
- Changes to public interfaces or data formats.

For minor, localized changes with an obvious implementation, such as straightforward bug fixes, documentation corrections, or small maintenance tasks, the agent may proceed without a separate planning approval, provided the implementation remains within the requested scope.

### Responsibility and Transparency

The agent is responsible for the quality of its technical investigation, recommendations, and implementation.

The user retains authority over the approved development direction and significant engineering trade-offs.

User approval does not replace the agent's responsibility to identify technical risks, verify correctness, and report limitations honestly.

The agent must not present an unverified implementation plan as a proven solution.

## 5. Investigate Before Refactoring

Refactoring must have a clear purpose.

Before proposing or performing a substantial refactoring:

1. Identify the existing problem.
2. Determine its actual cause.
3. Understand which components and interfaces are affected.
4. Evaluate whether a smaller change would solve the problem.
5. Consider the risks and verification requirements.

Do not rewrite working code solely to achieve a theoretically cleaner architecture.

Preserve existing behavior unless changing it is an explicit part of the task.

## 6. Make Changes Incrementally

Prefer small, logically complete changes.

- Keep modifications focused on a single coherent objective.
- Avoid combining unrelated changes.
- Preserve useful development history.
- Make changes easy to review and verify.
- Avoid unnecessary modifications to files outside the task scope.

Do not overwrite, discard, or revert existing developer work without explicit authorization.

Never assume that uncommitted changes are disposable.

## 7. Verify Changes

Verification is part of implementation, not an optional final step.

After making changes:

- Run relevant tests when available.
- Perform appropriate build or integration checks.
- Check affected interfaces and dependencies.
- Examine potential regressions.
- Verify that the implementation satisfies the original requirements.

Do not claim that something works merely because the code looks correct.

Clearly distinguish between:
- Verified behavior.
- Partially verified behavior.
- Unverified assumptions.
- Known limitations.

Do not introduce large collections of speculative tests or infrastructure when a focused sanity check is sufficient.

## 8. Handle Errors and Data Carefully

Las2Therion processes scientific and spatial data. Data integrity is therefore essential.

- Never silently discard input information.
- Do not hide failures behind fallback behavior without justification.
- Preserve data ordering and associations where they are semantically significant.
- Validate assumptions about data structures and coordinate representations.
- Make failure conditions explicit.
- Avoid producing apparently valid output from incomplete or corrupted processing.

Any change affecting computational results must be evaluated for its impact on correctness.

## 9. Research and Technical Decisions

Use evidence rather than assumptions when investigating technical problems.

When external documentation, source code, or experiments are necessary:

- Prefer authoritative and relevant sources.
- Verify compatibility with the project's actual dependencies and versions.
- Distinguish documented behavior from observed behavior.
- Avoid presenting speculative explanations as established facts.

When multiple approaches are viable, compare them using the project's development efficiency, correctness, complexity, and maintenance requirements.

Do not select an approach solely because it is fashionable or widely used.

## 10. Dependencies and Tooling

Avoid introducing new dependencies without a clear justification.

Before adding or replacing a dependency:

- Check whether existing project dependencies already provide the required functionality.
- Consider compatibility with supported Python and CloudCompare versions.
- Evaluate maintenance and distribution implications.
- Explain why the dependency is necessary.

Do not silently change dependency versions, build configuration, or packaging behavior as part of an unrelated task.

## 11. Git and Pull Requests

Keep version control changes understandable and reviewable.

- Do not rewrite published history without authorization.
- Do not force-push or perform destructive Git operations without explicit approval.
- Do not silently discard existing commits or working-tree changes.
- Keep commits logically coherent.
- Keep Pull Requests focused on a single objective.

Before performing merges, rebases, resets, or other history-changing operations, inspect the current repository state and communicate relevant risks.

## 12. Communication and Reporting

Maintain clear communication throughout the development process.

Before substantial changes, explain the intended approach when the task requires architectural or technical decisions.

When reporting completed work, include:

- What was changed.
- Why the change was necessary.
- Which files or components were affected.
- What verification was performed.
- Any known limitations or remaining issues.

Never claim that tests, builds, or other checks passed unless they were actually executed and their results were observed.

If an implementation cannot be completed or verified, state this explicitly.

## 13. Developer Authority

AI agents assist with engineering work; they do not independently determine project direction.

The developer retains authority over:

- Architectural decisions.
- Scope changes.
- Significant refactoring.
- Dependency and tooling changes.
- Public interface changes.
- Trade-offs affecting project direction.

Agents should investigate, propose, explain, and implement approved decisions rather than silently making significant project-level decisions.

---

## Final Guideline

The objective of AI-assisted development is to improve the efficiency and reliability of Las2Therion development.

Agents should reduce the developer's workload without reducing transparency, correctness, or control over the project.

When uncertain, investigate first, communicate clearly, and avoid irreversible or unnecessarily broad changes.
