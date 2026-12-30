"""The app's flow: one screen, and the way out. SCREEN and FLOW are layouts that the game ships and never opens."""

from kit import node

FLOW = "phone/app_payment/controls/payment_payee_transfer_card"
SCREEN = "phone/app_payment/controls/payment_transfer_card"
HOST = "MV_Phone.PAN_PhoneContainer.VB_PhoneScaler.PAN_PhoneContent.PAN_PhoneHost"


def target(step):
    return node("TargetPath", node("pathElements", node("Item", text=step)))


def flow():
    scene = node(
        "State",
        node("ParentPath", text=HOST),
        node("TransitionModule", node("TryToHideOnSuspended", value="bool:false")),
        node("SceneName", text=SCREEN),
        type="StateUIObjectStreamedSceneHost",
    )
    show = node(
        "Item",
        node("ID", text="app_saltgrass_main"),
        scene,
        node("LinkMap", node("Item", target("exit_app"), node("LinkInfo", text="LINK_TO_EXTERNAL"), key="exit_app")),
    )
    resource = node("Item", node("Name", text=SCREEN), type="UIObjectSceneStreamingDependencyResource")
    return node(
        "rage__fwuiFlowBlock",
        node("ID", text="app_saltgrass"),
        node("EntryPoints", node("Item", target("app_saltgrass_main"), node("ID", text="default"))),
        node("ExitPoints", node("Item", node("ID", text="exit_app"))),
        node(
            "FlowRoot",
            node("ID", text="code_generated_resource_loader"),
            node("State", node("Resources", resource), type="rage__StateResourceLoader"),
            node("LinkMap", node("Item", target("app_saltgrass_main"), key="next")),
            node("Children", show),
        ),
    )
