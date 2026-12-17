# Contributing Guidelines

Welcome! We're glad that you would like to contribute to MuseScore. You can contribute in various ways:

## Testing: reporting bugs and issues
Please find instructions for downloading the latest test builds at [Downloading and running test builds](https://github.com/musescore/MuseScore/wiki/Downloading-and-running-test-builds).
If you have found a bug or issue, please let us know! You can find the preferred way to do this at [Reporting bugs and issues](https://github.com/musescore/MuseScore/wiki/Reporting-bugs-and-issues).

## Development: fixing bugs or building features

### Pull request or issue?

Before jumping into development, it is important to ask yourself whether you should be opening a pull request or an issue. It has never been easier for someone to change the code and open a pull request, but this is not always the preferred approach.

An issue is the first port of call; if you've found a bug or wish to see a new feature added to MuseScore Studio, this is the place where the community and internal team work together to define the expected behaviour and design. With the exception of small, obvious changes, pull requests should always link to an issue that has been discussed and prioritized by the internal team (i.e., it has a priority label - [P0](https://github.com/musescore/MuseScore/issues?q=state%3Aopen+label%3A%22P0%22), [P1](https://github.com/musescore/MuseScore/issues?q=state%3Aopen+label%3A%22P1%22), [P2](https://github.com/musescore/MuseScore/issues?q=state%3Aopen+label%3A%22P2%22), etc).

It is also worth remembering that MuseScore Studio can be extended through its [plugin API](https://handbook.musescore.org/customization/plugins). Instead of opening a pull request to change the application's core functionality, you may find that the functionality you're looking for could be captured by your own custom plugin.

### The development process

We see contributing to development as a process of building a working relationship between the contributor and maintainers. The best way of doing this is for contributors to start small (typically with issues tagged [good first issue](https://github.com/musescore/MuseScore/issues?q=is%3Aopen+label%3A%22good+first+issue%22), [good second issue](https://github.com/musescore/MuseScore/issues?q=is%3Aopen+label%3A%22good+second+issue%22), and [community](https://github.com/musescore/MuseScore/issues?q=is%3Aopen+label%3Acommunity)) demonstrating solid project knowledge as they build up to larger tasks. Generally speaking, large PRs from newer contributors are not accepted as it is hard for maintainers to verify that the changes have been given the proper care and attention.

It is always recommended to comment asking whether a given issue is free before jumping in with an implementation. This gives the maintainers an opportunity to advise the contributor on implementation/design details, and avoids the possibility of multiple people working on an issue at once.

Contributors should take on no more than 3 tasks at a time, with each task normally corresponding to a single PR (a "task" being a fix for a given bug report, a fix for a collection of related bugs, the implementation of a feature request, etc). This keeps the review backlog manageable given the internal team's limited reviewing capacity, and encourages contributors to see their existing contributions through before starting new ones. So before making a start, take a moment to think about where you’d like to focus your efforts.

If you're new to the process of fixing bugs and managing pull requests, you can check out our [suggested Git workflow](https://musescore.org/en/handbook/developers-handbook/finding-your-way-around/git-workflow) and our step-by-step guidance on [setting up a developer environment](https://github.com/musescore/MuseScore/wiki/Set-up-developer-environment). Detailed documentation of past developer decisions/discussions for MuseScore Studio, the Muse framework, and Audacity can be found in the [dev-docs](https://github.com/musescore/dev-docs) repository. For changes that alter the engraving layout, please take a moment to read the [Visual Test (VTest) README](https://github.com/musescore/MuseScore/blob/main/vtest/README.md).

### Before opening a pull request

When you're ready to open a PR, please ensure that:
- The [Code Guidelines](https://github.com/musescore/dev-docs/blob/main/CodeGuidelines.md) have been followed
- You have read and understood our [AI/LLM Usage Policy for Contributors](https://github.com/musescore/musescore/blob/main/AI_POLICY.md)
- The [Contributor License Agreement](https://musescore.org/cla) has been signed
- The [Contributor Checklist](https://github.com/musescore/MuseScore/blob/main/.github/pull_request_template.md) has been filled out (this is present in the default PR description when opening a PR via the GitHub interface).

Failure to follow the above guidelines may result in your PR being closed.

## Translation
For information about helping to translate and localise MuseScore, please refer to [Help translate MuseScore Studio](https://github.com/musescore/MuseScore/wiki/Help-translate-MuseScore-Studio).

## Offering support to other users
You are welcome to help answering questions from users at the [MuseScore.org forum](https://musescore.org/forum) and in the `#support` channel of our [Discord Server](https://discord.gg/HwHhXEbJ4r).