#include "TestSupport.h"
#include "../Source/Automation/Recipe.h"
using namespace Test;
static Suite automation("automation", [] {
    run("automation parser", [] {
        auto recipe = Automation::parse("# hi\nopen form id=\"a b\"\nset key hello \"world\"\neach list 2\nif key ${row.id}\nlog ${row.label}\nend\nend\n", {{"ROOT", "/root"}, {"RECIPE", "/recipes"}});
        check(recipe.errors.empty(), "valid recipe");
        check(recipe.steps.size() == 3 && recipe.steps[0].args[1] == "id=a b", "quoted parameter");
        checkEqual(recipe.steps[1].args[1], "hello \"world\"", "rest of line");
        check(recipe.steps[2].body[0].body.size() == 1, "nested blocks");
        auto bad = Automation::parse("end\nwait nope\nlog ${row.id}\nunknown\nif x y\n", {});
        check(bad.errors.size() == 5 && bad.errors[0].line == 1 && bad.errors[4].line == 5, "errors include line numbers");
    });
});
