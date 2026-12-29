""" PIO custom test runner：assert 型 native 测试。
程序打印 ALL PASS 且退出码 0 → PASSED；assert 失败 abort（非零退出）→ ERRORED。"""
import click

from platformio.test.result import TestCase, TestStatus
from platformio.test.runners.base import TestRunnerBase


class CustomTestRunner(TestRunnerBase):
    def on_testing_line_output(self, line):
        click.echo(line, nl=False)
        if "ALL PASS" in line:
            self.test_suite.add_case(
                TestCase(
                    name=f"{self.test_suite.env_name}:{self.test_suite.test_name}",
                    status=TestStatus.PASSED,
                )
            )