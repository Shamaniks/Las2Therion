# Development Principles

This document defines the engineering principles that guide the development of Las2Therion. It establishes the criteria for technical decisions, implementation strategies, and long-term project maintenance.

These principles are intended to guide development, not impose rigid methodologies. Their application should always account for the actual context, constraints, and goals of the project.

## 1. Development Efficiency

The primary criterion for evaluating engineering decisions is **development efficiency**.

Development efficiency means the speed and reliability with which we can:

- Investigate problems and understand existing behavior.
- Formulate and test hypotheses.
- Implement and validate changes.
- Identify and resolve defects.
- Maintain and extend the project over time.

This is not synonymous with minimizing code execution time or maximizing runtime performance.

A solution that is easier to understand, investigate, test, modify, and maintain may be preferable even if it is not the most computationally efficient option.

Runtime performance remains important, but it should be evaluated in the context of overall development efficiency.

## 2. Pragmatic Engineering

Engineering methodologies and practices are tools, not goals in themselves.

We do not follow methodologies dogmatically. We adopt practices when they provide tangible benefits in the current context and adapt or disregard them when they do not.

The following principles are particularly relevant:

- **Fail Fast** — detect errors, invalid assumptions, and unexpected conditions as early as possible.
- **KISS (Keep It Simple, Stupid)** — prefer straightforward solutions over unnecessary complexity.
- **YAGNI (You Aren't Gonna Need It)** — avoid implementing functionality without a justified current need.
- **DRY (Don't Repeat Yourself)** — avoid unnecessary duplication of knowledge and logic.
- **SRP (Single Responsibility Principle)** — keep components focused on clearly defined responsibilities.
- **Separation of Concerns** — separate distinct areas of responsibility to reduce coupling and simplify development.
- **Evidence-Based Engineering** — base technical decisions on verifiable evidence, experiments, measurements, and actual implementation behavior.

These practices should be applied with judgment rather than treated as unconditional rules.

## 3. Understand Before Implementing

Changes should be based on an adequate understanding of the problem and the existing implementation.

Development should generally follow two stages:

### Understand

Before implementation:

- Investigate the problem and its underlying causes.
- Examine the relevant existing code and architecture.
- Identify dependencies, constraints, and potential side effects.
- Consider alternative approaches when appropriate.
- Establish what constitutes a correct result.

### Implement & Verify

After understanding the problem:

- Implement the selected solution.
- Verify its behavior against the original requirements.
- Check relevant edge cases and potential regressions.
- Confirm that the implementation actually solves the identified problem.

Avoid making substantial changes based on superficial understanding or unverified assumptions.

## 4. Explicit Behavior and Data Integrity

Prefer explicit, predictable, and verifiable behavior.

The implementation should not silently conceal errors, discard information, or produce seemingly valid results when underlying operations have failed.

Particular attention should be paid to:

- Data integrity and consistency.
- Preservation of input information.
- Explicit handling of invalid states and exceptional conditions.
- Predictable behavior across processing stages.
- Clear distinction between successful results and incomplete or invalid operations.

Silent data loss and undetected corruption are especially unacceptable in scientific and computational workflows.

## 5. Incremental Development

Prefer small, logically complete, independently verifiable changes over large, unrelated modifications.

Incremental development improves:

- The ability to identify the source of regressions.
- The reliability of testing.
- The clarity of code reviews.
- The ability to experiment and revise technical decisions.
- The overall maintainability of the project.

Pull Requests should be atomic: each should represent a coherent change with a clearly defined purpose.

Avoid combining unrelated features, refactoring, and bug fixes into a single change without a compelling reason.

## 6. Preserve Development History

Version control history is an important engineering resource.

Preserve meaningful development history whenever practical.

Commits and Pull Requests should make it possible to understand:

- What changed.
- Why the change was necessary.
- How the implementation evolved.

Avoid unnecessarily rewriting history or removing useful intermediate development context.

The goal is to maintain a comprehensible record of the project's evolution.

## 7. Manage Technical Debt

Technical debt is a normal part of software development, but it must remain visible and manageable.

It should not be ignored merely because the current implementation works.

Technical debt can increase the cost and risk of future development just as defects can. It should therefore be tracked, evaluated, and addressed according to its actual impact.

When making engineering decisions:

- Consider the long-term maintenance cost.
- Distinguish acceptable compromises from structural problems.
- Avoid introducing unnecessary complexity or coupling.
- Address existing debt when its impact justifies the effort.
- Do not attempt to eliminate all technical debt indiscriminately.

The objective is not architectural perfection, but sustainable development.

## 8. Correctness Before Optimization

Correctness is a prerequisite for optimization.

The preferred approach is:

1. Establish a correct and understandable implementation.
2. Verify its behavior.
3. Measure actual performance.
4. Identify meaningful bottlenecks.
5. Optimize where measurements justify doing so.
6. Verify that optimization has not compromised correctness.

Avoid premature optimization and complexity introduced solely for hypothetical performance improvements.

For computational algorithms, mathematical correctness, data consistency, and reproducibility take priority over execution speed.

## 9. Python-First Computational Core

The computational core of Las2Therion should prioritize Python and its scientific computing ecosystem.

This approach is based primarily on development efficiency rather than language preference alone.

Python provides a productive environment for:

- Numerical computation with NumPy.
- Scientific algorithms and spatial processing with SciPy.
- Rapid prototyping and experimentation.
- Investigation and validation of mathematical approaches.
- Integration with the broader scientific computing ecosystem.

The computational core should remain independent of specific user interfaces.

This separation allows the same backend to serve different frontends without duplicating computational logic.

Performance-critical operations should be optimized when necessary, without prematurely sacrificing the productivity and flexibility of the Python-based development environment.

The architecture should also avoid unnecessary obstacles to future GPU acceleration and other computational improvements.

## 10. Avoid Unnecessary Rewrites

Working code should not be rewritten solely to achieve a theoretically cleaner or more ideal architecture.

Refactoring must have a justified purpose, such as:

- Resolving an existing structural problem.
- Reducing meaningful complexity.
- Improving maintainability.
- Removing unnecessary coupling.
- Enabling required functionality.
- Addressing technical debt that materially affects development.

Architectural improvements should provide tangible benefits relative to their implementation cost and associated risks.

Preserve existing behavior unless changing it is an explicit and justified objective.

---

## Applying These Principles

These principles provide the foundation for engineering decisions throughout Las2Therion.

They are not a rigid development methodology or a checklist that must be mechanically applied to every change.

When principles appear to conflict, evaluate the actual context and prioritize the solution that best supports the long-term development efficiency, correctness, and maintainability of the project.

The purpose of these principles is to help Las2Therion evolve reliably without introducing unnecessary complexity or sacrificing the ability to investigate, experiment, and improve its computational methods.
