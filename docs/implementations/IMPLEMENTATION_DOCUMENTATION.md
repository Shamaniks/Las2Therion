# Implementation & Technology

**Version:** 1.0.0  
**Scope:** Implementation details, technology choices, and technical rationale for Las2Therion

## 1. Purpose

Documentation describes the concrete software implementation of the project's methods, algorithms, and functionality.

Its purpose is to explain how mathematical and algorithmic solutions are translated into code, which technologies and tools are used, why particular implementation approaches were chosen, and what opportunities exist for further improvement.

The documentation should provide an understanding not only of the current implementation, but also of the technical reasoning behind it, enabling informed decisions about future modifications, optimizations, and replacements.

**The central question of this level is: How is a solution implemented, why is it implemented this way, and how can it be improved?**

## 2. Scope

Documentation covers the following aspects.

### 2.1. Method and Algorithm Implementation

Documents the concrete software implementation of methods and algorithms:

- Functions, classes, and APIs used.
- The sequence of major computational operations.
- Implementation details of individual algorithm stages.
- Data structures employed.
- Input data preparation and transformations.
- Result generation and representation.
- Technical implementation details that affect behavior.

The description should explain significant implementation details without replacing the mathematical and algorithmic documentation provided at Level 2.

### 2.2. Technology and Library Selection

Significant technology choices should be documented, including:

- The purpose of the technology or library.
- The problems it solves within the project.
- The features and interfaces being used.
- Why the particular tool was selected.
- Alternative implementation approaches.
- Limitations and trade-offs associated with the choice.
- Dependencies introduced by its use.

Technology selection should not be limited to individual libraries. Different approaches to implementing computations may also be considered.

Examples include:

- Standard Python facilities.
- NumPy and other high-level libraries.
- Specialized numerical libraries, including BLAS and LAPACK.
- C++ and specialized libraries such as Eigen.
- Native Python extensions.
- SIMD and hardware-specific acceleration.
- Compiled modules and dynamic libraries.
- Hybrid implementations combining multiple programming languages.

Technology selection should be considered together with the way the chosen technology integrates into the project.

### 2.3. Computational Implementation Approaches

Documents the technical approaches used to perform computations:

- Loop-based processing.
- Vectorized operations.
- Array-based computations.
- Parallel processing.
- Specialized computational libraries.
- Native computational kernels.
- Hardware-oriented implementations.
- Hybrid approaches.

When relevant, different implementation levels of the same operation may be considered, ranging from high-level code to specialized low-level computational solutions.

### 2.4. Data Representation and Processing

Documents the technical aspects of data representation within the implementation:

- Data types.
- Data formats and array dimensions.
- Memory layout and organization.
- Data access and processing characteristics.
- Conversions between representations.
- Data copying and transfer.
- Memory ownership and resource management.
- Compatibility between representations used by different libraries and programming languages.

Particular attention should be given to decisions that significantly affect performance, numerical accuracy, or implementation complexity.

### 2.5. Interoperability Between Technologies and Programming Languages

When an implementation uses multiple programming languages, libraries, or execution environments, their interoperability should be documented.

Relevant topics include:

- Calling native code from Python.
- Calling Python from C++.
- Interoperability through dynamic libraries (DLLs/shared libraries).
- Python bindings.
- Embedded Python Runtime.
- Data transfer between languages.
- ABI compatibility and compilation requirements.
- Memory management and object lifetimes.
- Cross-language invocation overhead.

Different execution models may be considered, ranging from calling individual native functions from Python to integrating compiled Python modules into C++ applications.

The chosen approach should be determined by the requirements of the task rather than by a general preference for a particular programming language.

### 2.6. Performance and Optimization

Documents significant performance characteristics of the implementation:

- Computational complexity.
- Memory consumption.
- Dependence on input data size.
- Implementation bottlenecks.
- Overhead introduced by abstractions.
- Data copying and transfer overhead.
- Parallelization opportunities.
- Hardware utilization.
- Applied optimizations and their results.

Optimizations should be documented according to their practical significance.

It is not necessary to document every minor optimization. However, decisions that significantly affect performance or future implementation development should be properly justified.

### 2.7. Numerical Accuracy and Correctness

Documents implementation-specific aspects of numerical computation:

- Numerical data type selection.
- Representation precision limitations.
- Error accumulation.
- Overflow and precision loss.
- Boundary-value behavior.
- Numerical operation characteristics of the libraries being used.
- Potential result differences between alternative implementations.

The mathematical foundations and numerical properties of an algorithm belong to Level 2. This section focuses on the consequences of specific software implementation choices.

### 2.8. Errors and Technical Limitations

Documents significant implementation-specific behavior:

- Potential errors originating from used APIs.
- Handling of invalid input data.
- Library and technology limitations.
- Data type and format restrictions.
- Memory and resource management constraints.
- Platform-specific limitations.
- Conditions under which the implementation may behave incorrectly or become inefficient.

## 3. Technical Decision Rationale

Significant implementation decisions should have a technical justification.

The following structure is recommended when documenting such decisions:

1. **Problem** — What technical problem needs to be solved?
2. **Chosen Approach** — How is it addressed in the current implementation?
3. **Selection Criteria** — What factors influenced the decision?
4. **Alternatives** — What other approaches exist or were considered?
5. **Advantages** — What properties does the chosen approach provide?
6. **Disadvantages and Trade-offs** — What limitations or additional costs does it introduce?
7. **Improvement Opportunities** — What changes could potentially improve the implementation?

Not every item must be explicitly addressed for every decision. The required depth depends on the significance of the particular decision.

## 4. Comparison of Alternative Implementations

When evaluating alternatives, performance alone should not determine the comparison.

Depending on the task, relevant criteria may include:

- Computational performance.
- Memory consumption.
- Data copying and transfer overhead.
- Implementation complexity.
- Ease of debugging and testing.
- Maintenance complexity.
- Further optimization potential.
- Cross-platform portability.
- Integration complexity.
- Reliability and predictability.
- Development and long-term maintenance costs.

No programming language, library, or implementation approach should be considered universally preferable.

The choice should be based on the characteristics and requirements of the specific operation.

## 5. Performance and Experimental Validation

When a technical decision is justified by performance, its claimed advantages should be supported by measurements or other verifiable evidence.

When conducting comparative experiments, the following information should be recorded where relevant:

- Hardware configuration.
- Versions of the libraries and tools used.
- Compiler versions and build configuration.
- Characteristics and size of test data.
- Measurement conditions.
- Measurement methodology.
- Obtained results.

Comparisons should be conducted under conditions that allow their results to be interpreted correctly.

General claims about the performance of technologies should not be made without specifying the conditions under which they were obtained.

However, comprehensive comparative studies are not mandatory for every implementation.

## 6. Input Data and Implementation Results

Documentation should describe the technical requirements for input data and the characteristics of generated results.

Relevant aspects include:

- Expected data types.
- Dimensions and formats.
- Required and optional parameters.
- Valid values and constraints.
- Input data prerequisites.
- Handling of missing or invalid values.
- Returned data formats.
- Possible errors and their triggering conditions.

The documentation should make it possible to understand what data a particular implementation requires and what results it produces.

The structural mechanisms through which these data are transferred between system components, as well as invocation sequences, belong to Level 4.

## 7. Examples

Examples should demonstrate significant implementation-specific characteristics.

Depending on the subject, they may include:

- Examples of library function usage.
- Demonstrations of specific data processing approaches.
- Comparisons of alternative implementations.
- Data conversion examples.
- API behavior demonstrations.
- Performance measurement results.
- Examples of technical limitations and boundary cases.

Examples should follow the explanation of the corresponding implementation decision and help verify the reader's understanding.

They should not replace the explanation itself or become collections of unrelated code fragments.

## 8. Source Code and External References

Documentation should make it possible to locate the corresponding implementation.

Recommended references include:

- Links to source files.
- Links to specific functions and classes.
- Links to official library documentation.
- Links to relevant APIs.
- Links to technical specifications.
- Links to experimental results and related materials.

Descriptions must correspond to the current state of the code.

Documentation should not mechanically reproduce source code. Its primary purpose is to explain technical decisions, their rationale, consequences, and limitations.

## 9. Documentation Depth

The amount of detail should depend on the significance of the technical decision.

Three general categories may be distinguished:

**Ordinary Decisions**

A brief description of the purpose, implementation approach, and relevant characteristics is sufficient.

**Significant Decisions**

The documentation should explain the rationale, advantages, limitations, and possible alternatives.

**Critical or Non-Trivial Decisions**

Detailed technical explanations are required, potentially including implementation specifics, comparative analysis, experimental results, and practical examples where necessary.

Documentation depth should be determined by the significance of the decision for correctness, performance, reliability, and future project development, rather than by the number of lines of code or the subjective complexity of the technology.

## 10. Improvement Opportunities

Documentation should help identify potential improvements to existing implementations.

Known limitations and promising directions for further development should be documented where relevant.

Examples include:

- Replacing an existing library.
- Adopting a different computational approach.
- Reducing unnecessary data conversions and copies.
- Revising data structures.
- Moving computations into native code.
- Utilizing specialized hardware capabilities.
- Eliminating identified bottlenecks.
- Simplifying the implementation without losing required properties.

It is important to distinguish between:

- Confirmed limitations of the current implementation.
- Suspected limitations.
- Potential improvement opportunities.
- Evaluated and rejected alternatives.

A hypothetical optimization opportunity should not be presented as a proven advantage of an alternative implementation.

Separate investigations of alternative technologies may be documented when practical needs arise, but they are not a mandatory standalone section for every algorithm.

## 11. Documentation Maintenance

- Documentation must reflect the actual implementation.
- Planned decisions must be clearly distinguished from implemented ones.
- Significant implementation changes require reviewing the corresponding documentation.
- Outdated information and justifications must be updated.
- Historical decisions may be retained when they help explain the reasoning behind the current implementation.
- References to source code and external resources must remain relevant and valid.

## 12. Level Boundaries

describes the technical implementation of individual methods, algorithms, and software functionality.

The separation between documentation levels must be maintained:

| Subject | Level |
|---|---:|
| Application purpose and user instructions | 1 |
| Mathematical foundations and algorithm descriptions | 2 |
| Concrete software implementation of algorithms | 3 |
| Libraries, technologies, and APIs used | 3 |
| Technical input and output requirements | 3 |
| Implementation details of individual modules | 3 |
| System and component structure | 4 |
| Relationships between components | 4 |
| Data flows between components | 4 |
| Invocation and interaction mechanisms | 4 |
| Inter-component contracts | 4 |

When a subject touches multiple levels, each aspect should be documented in its appropriate place. The same content should not be duplicated; related documents should reference one another instead.

---

## Guiding Principle

documentation must provide sufficient technical understanding of an implementation to support its study, maintenance, modification, and further improvement.

It should explain not only what was implemented, but also why it was implemented that way, what consequences the chosen approach has, and what opportunities exist to improve it.

The standard does not prescribe specific programming languages, libraries, architectural approaches, or optimization techniques. Instead, it establishes requirements for the completeness, justification, and accuracy of technical documentation.
