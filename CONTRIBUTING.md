# Contributing to Las2Therion

Thank you for your interest in contributing to Las2Therion!

Contributions of all kinds are welcome, including bug reports, feature proposals, algorithm improvements, documentation, testing, and code contributions.

This document describes the general contribution workflow and expectations for changes submitted to the project.

For the engineering philosophy behind these guidelines, see [DEVELOPMENT_PRINCIPLES.md](DEVELOPMENT_PRINCIPLES.md).

## 1. Before Contributing

Before starting work on a significant change:

- Check existing issues and Pull Requests to avoid duplicating ongoing work.
- Understand the relevant parts of the project.
- Review existing implementation and architectural boundaries.
- Discuss substantial changes before investing significant development effort.

For small bug fixes and straightforward improvements, opening a discussion beforehand is not necessary.

For major features, architectural changes, or changes to computational methods, discussing the approach first is strongly encouraged.

## 2. Types of Contributions

Contributions may include:

- **Bug fixes** — correcting existing incorrect behavior.
- **Features** — adding new functionality.
- **Algorithm improvements** — improving computational methods, accuracy, or reliability.
- **Performance improvements** — optimizing identified bottlenecks.
- **Refactoring** — improving internal structure without unnecessarily changing existing behavior.
- **Testing** — adding or improving tests and validation procedures.
- **Documentation** — improving technical explanations, installation instructions, and development documentation.

All contributions should have a clear purpose and fit the project's direction.

## 3. Development Workflow

A typical contribution follows these steps:

1. Identify a problem or improvement opportunity.
2. Investigate the existing implementation.
3. Define the intended result.
4. Choose an appropriate implementation approach.
5. Make focused changes.
6. Verify the implementation.
7. Submit a Pull Request.

The exact workflow may vary depending on the size and nature of the contribution.

Avoid unnecessary procedural overhead for small changes.

## 4. Code and Architecture

Contributions should respect the existing project architecture.

In particular:

- Keep shared computational logic independent of specific frontends.
- Avoid duplicating functionality between frontends.
- Preserve clear separation of responsibilities.
- Prefer straightforward and maintainable implementations.
- Avoid unnecessary abstractions and dependencies.
- Preserve existing behavior unless a change is intentional.

The computational core follows a Python-first approach, using the scientific Python ecosystem where appropriate.

Frontend-specific functionality should remain within its respective frontend.

Architectural changes should be justified by concrete development or maintenance benefits.

## 5. Correctness and Testing

Correctness is more important than premature optimization.

Contributors should verify that their changes work as intended.

Depending on the nature of the contribution, verification may include:

- Running existing tests.
- Performing relevant build checks.
- Testing affected functionality manually.
- Checking representative input data.
- Validating computational results.
- Checking for regressions in existing behavior.

For changes affecting algorithms or scientific data processing, explain the expected behavior and how it was validated.

Do not claim that a change is fully tested if only limited checks were performed.

When complete verification is not possible, describe the limitations.

## 6. Data Integrity

Las2Therion operates on spatial and trajectory data. Changes affecting data processing require particular care.

Contributions should avoid:

- Silent data loss.
- Unintended changes in point ordering.
- Unexplained filtering or subsampling.
- Incorrect associations between measurements and trajectory positions.
- Hidden changes to coordinate or timestamp interpretation.
- Producing incomplete results without reporting it.

Changes to data-processing behavior should be documented clearly, especially when they affect the interpretation or reproducibility of results.

## 7. Dependencies and Build Configuration

New dependencies and changes to existing dependencies should be justified.

Before introducing a dependency, consider whether existing tools already provide the required functionality.

Changes to build configuration, packaging, and supported environments should be made carefully and verified where possible.

Avoid introducing environment-specific assumptions that unnecessarily limit other contributors.

## 8. Git Workflow

Use focused branches for independent changes.

Keep commits logically coherent and provide meaningful commit messages that describe their purpose.

Avoid combining unrelated changes into a single Pull Request.

Preserve useful development history and avoid unnecessary rewriting of published commits.

Do not include unrelated formatting changes, generated files, temporary artifacts, or local environment configuration unless they are explicitly required.

## 9. Pull Requests

Pull Requests should represent atomic, logically complete changes.

A good Pull Request should:

- Have a clear and descriptive title.
- Explain the problem or motivation.
- Describe the implemented solution.
- Identify relevant changes in behavior or architecture.
- Include verification performed.
- Mention known limitations or unresolved issues.

For substantial changes, explain relevant alternatives or trade-offs when they help reviewers understand the decision.

Keep the scope focused. If additional improvements are discovered during implementation, consider submitting them separately.

Pull Requests should be reviewable without requiring reviewers to reconstruct unrelated development work.

## 10. Documentation

Documentation should reflect the actual state of the project.

When changing functionality, architecture, installation, or development workflows, update the relevant documentation where necessary.

Distinguish between:

- Existing functionality.
- Planned functionality.
- Experimental or incomplete functionality.

Avoid documenting assumptions as established behavior.

## 11. Discussions and Review

Technical discussions should focus on the problem, evidence, and practical consequences of proposed solutions.

Constructive criticism and alternative approaches are welcome.

Review feedback should be addressed based on its technical merits, while maintaining the project's architectural consistency and long-term maintainability.

Not every suggestion needs to be adopted. Technical decisions should be justified rather than determined by convention or personal preference alone.

---

## Final Note

The goal of contributing to Las2Therion is to improve the project while keeping its development understandable, efficient, and sustainable.

We value well-investigated solutions, clear reasoning, reliable implementations, and focused contributions over unnecessary complexity or procedural formalities.

Thank you for helping improve Las2Therion!
